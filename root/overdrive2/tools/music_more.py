"""Bespoke 56-64 bar cassettes 4..7 for OVERDRIVE 2:
  4. MUSIC_CITY_NEON  — Indigo Ring: slick nocturnal electro-funk (4/4, 120 BPM, C minor, 56 bars)
  5. MUSIC_UNDERPASS  — Sodium Motorik: hypnotic Krautrock tunnel drive (4/4, 120 BPM, G minor, 56 bars)
  6. MUSIC_STEEL      — Iron Cranes: heavy half-time harbour dub-groove (4/4, 120 BPM, E minor, 56 bars)
  7. MUSIC_FLATS      — Salt Mirror: drum machine & one hypnotic bass (4/4, 120 BPM, E minor, 64 bars)

Every cassette uses a full multi-section form (Intro - A - A' - B - A - C(Breath) - B' - Turn)
with a distinct tempo feel, whistleable melody, bass that walks elsewhere in B/C,
a drop-out breath in C, and one featured instrument heard only in C.
"""
from music_theme import (
    Piece, Track, n,
    ANALOG_BASS, SUB_BASS, WARM_PAD, RHODES, NYLON, SYNTH_LEAD,
    ARP_PLUCK, BRASS_LEAD, CHOIR_OSC, GLASS_BELL,
    KICK, SNARE, HAT, RIM_CLAVE, ACID_BASS, ORGAN_SURF, NOTE_OCTAVE_OD,
)


def city_neon():
    """Cassette 4: Indigo Ring — slick nocturnal electro-funk (4/4, 120 BPM, C minor, 56 bars).
    Once-only instrument: jazz-funk ORGAN_SURF solo in C (bars 36..43)."""
    bars_n = 56
    beats = bars_n * 4

    A_prog = [
        ("C2", ["C4", "Eb4", "G4"]),
        ("Ab1", ["C4", "Eb4", "Ab4"]),
        ("Eb2", ["Bb3", "Eb4", "G4"]),
        ("Bb1", ["Bb3", "D4", "F4"]),
        ("C2", ["C4", "Eb4", "G4"]),
        ("F2", ["C4", "F4", "Ab4"]),
        ("Ab1", ["C4", "Eb4", "Ab4"]),
        ("G2", ["B3", "D4", "G4"]),
    ]
    B_prog = [
        ("Ab1", ["C4", "Eb4", "Ab4"]),
        ("Bb1", ["D4", "F4", "Bb4"]),
        ("G2", ["Bb3", "D4", "G4"]),
        ("C2", ["C4", "Eb4", "G4"]),
        ("F2", ["C4", "F4", "Ab4"]),
        ("Bb1", ["D4", "F4", "Bb4"]),
        ("Eb2", ["Bb3", "Eb4", "G4"]),
        ("G2", ["B3", "D4", "G4"]),
    ]
    # C (Breath): bass walks down C -> Bb -> Ab -> G -> F -> Eb -> D -> G
    C_prog = [
        ("C2", ["C4", "Eb4", "G4"]),
        ("Bb1", ["D4", "F4", "Bb4"]),
        ("Ab1", ["C4", "Eb4", "Ab4"]),
        ("G1", ["B3", "D4", "G4"]),
        ("F1", ["C4", "F4", "Ab4"]),
        ("Eb2", ["Bb3", "Eb4", "G4"]),
        ("D2", ["C4", "F4", "Ab4"]),
        ("G2", ["B3", "D4", "G4"]),
    ]
    Intro_prog = [A_prog[0], A_prog[0], A_prog[1], A_prog[7]]
    Turn_prog = [A_prog[5], A_prog[6], A_prog[0], A_prog[7]]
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

        # Layer 0 (Stand): syncopated nocturnal Rhodes stabs
        if is_breath:
            l0.chord(b, 2.2, RHODES, [n(ch[0]), n(ch[2])], 64)
        else:
            for off, dur, ld in ((0.0, 0.55, 86), (1.5, 0.45, 72), (2.5, 0.65, 80)):
                l0.chord(b + off, dur, RHODES, [n(x) for x in ch], ld)

        # Layer 1 (Roll): bouncy syncopated funk bassline + sleek pad
        if is_breath:
            l1.add(b, 3.6, SUB_BASS, n(bass), 152)
            l1.chord(b, 3.8, WARM_PAD, [n(x) for x in ch], 58)
        else:
            # Iconic electro-funk bass rhythm: 0, 0.75, 1.5, 2.0, 3.0, 3.5 (octave pop!)
            for off, semi, ld in ((0.0, 0, 168), (0.75, 0, 134), (1.5, 12, 142),
                                  (2.0, 0, 156), (3.0, 7, 138), (3.5, 12, 148)):
                l1.add(b + off, 0.42, ANALOG_BASS, n(bass) + semi, ld)
            l1.chord(b, 3.8, WARM_PAD, [n(x) for x in ch], 72 if not is_b else 80)

        # Layer 2 (Cruise): tight disco-funk kit (crisp open offbeat hats!)
        if is_breath:
            l2.add(b + 1.0, 0.16, RIM_CLAVE, 76, 86)
            l2.add(b + 3.0, 0.16, RIM_CLAVE, 76, 92)
            if i >= 42:
                l2.add(b + 3.5, 0.3, SNARE, 60, 124)
        elif not is_intro:
            for q in range(4):
                l2.add(b + q, 0.38, KICK, 46, 174)
            l2.add(b + 1.0, 0.36, SNARE, 62, 148)
            l2.add(b + 3.0, 0.36, SNARE, 62, 152)
            for s in range(8):
                l2.add(b + s * 0.5, 0.16 if s % 2 == 1 else 0.1, HAT,
                       76 if s % 2 == 1 else 66, 78 if s % 2 == 1 else 42)
        else:
            for s in range(8):
                l2.add(b + s * 0.5, 0.12, HAT, 72 if s % 2 == 1 else 66, 56 if s % 2 == 1 else 36)

        # Layer 4 (Overdrive): neon shimmer arp + brass stabs on chord changes
        if not is_intro and not is_breath:
            for s in range(8):
                l4.add(b + s * 0.5, 0.28, ARP_PLUCK, n(ch[s % 3]) + 12, 68 if s % 2 == 0 else 50)
            if i % 2 == 0:
                l4.add(b, 1.6, BRASS_LEAD, n(ch[2]) + 12, 76)

    def add_A(bar0, lifted=False):
        b0 = bar0 * 4
        mel = [
            (0.0, 1.0, "G5"), (1.0, 0.5, "Eb5"), (1.5, 1.0, "G5"), (2.5, 1.5, "C6"),
            (4.0, 1.5, "Ab5"), (5.5, 1.0, "Eb5"), (6.5, 1.5, "C5"),
            (8.0, 1.5, "G5"), (9.5, 0.5, "Bb5"), (10.0, 1.0, "G5"), (11.0, 1.0, "Eb5"),
            (12.0, 2.5, "F5"), (14.5, 1.5, "D5"),
            (16.0, 1.0, "G5"), (17.0, 0.5, "Bb5"), (17.5, 1.0, "C6"), (18.5, 1.5, "Eb6"),
            (20.0, 1.5, "C6"), (21.5, 1.0, "Ab5"), (22.5, 1.5, "F5"),
            (24.0, 1.5, "Eb5"), (25.5, 1.0, "C5"), (26.5, 1.5, "Eb5"),
            (28.0, 3.0, "D5"),
        ]
        for off, dur, p in mel:
            l3.add(b0 + off, dur, SYNTH_LEAD, n(p), 132 if lifted else 124, flags=NOTE_OCTAVE_OD)
            if lifted and off in (0.0, 16.0):
                l3.add(b0 + off, dur, RHODES, n(p) - 12, 78)

    def add_B(bar0, climax=False):
        b0 = bar0 * 4
        mel = [
            (0.0, 1.5, "Eb6"), (1.5, 0.5, "C6"), (2.0, 2.0, "Ab5"),
            (4.0, 1.5, "D6"), (5.5, 0.5, "Bb5"), (6.0, 2.0, "F5"),
            (8.0, 1.5, "Bb5"), (9.5, 0.5, "G5"), (10.0, 2.0, "D5"),
            (12.0, 1.5, "Eb5"), (13.5, 1.0, "G5"), (14.5, 1.5, "C6"),
            (16.0, 1.5, "C6"), (17.5, 0.5, "Ab5"), (18.0, 2.0, "F5"),
            (20.0, 1.5, "Bb5"), (21.5, 0.5, "F5"), (22.0, 2.0, "D5"),
            (24.0, 2.0, "G5"), (26.0, 2.0, "Eb5"),
            (28.0, 3.2, "G5"),
        ]
        for off, dur, p in mel:
            l3.add(b0 + off, dur, SYNTH_LEAD, n(p), 134, flags=NOTE_OCTAVE_OD)
            if climax:
                l3.add(b0 + off, dur, BRASS_LEAD, n(p) - 12, 74)

    add_A(4, False)
    add_A(12, True)
    add_B(20, False)
    add_A(28, False)

    # Section C (bars 36..43): THE BREATH — cool jazz-funk ORGAN_SURF solo (appears ONLY here!)
    c_org = [
        (0.0, 1.5, "G5"), (1.5, 0.5, "Eb5"), (2.0, 1.5, "C5"),
        (4.0, 1.5, "F5"), (5.5, 0.5, "D5"), (6.0, 1.5, "Bb4"),
        (8.0, 1.5, "Eb5"), (9.5, 0.5, "C5"), (10.0, 1.5, "Ab4"),
        (12.0, 2.5, "B4"), (14.5, 1.0, "D5"),
        (16.0, 1.5, "C5"), (17.5, 0.5, "F5"), (18.0, 1.5, "Ab5"),
        (20.0, 1.5, "G5"), (21.5, 0.5, "Eb5"), (22.0, 1.5, "Bb4"),
        (24.0, 2.0, "C5"), (26.0, 1.5, "F5"),
        (28.0, 3.0, "G5"),
    ]
    for off, dur, p in c_org:
        l3.add(36 * 4 + off, dur, ORGAN_SURF, n(p), 116)

    add_B(44, True)
    for off, dur, p in ((0.0, 2.0, "Ab5"), (2.0, 2.0, "F5"), (4.0, 2.0, "Eb5"),
                        (6.0, 2.0, "C5"), (8.0, 2.5, "G5"), (12.0, 3.0, "D5")):
        l3.add(52 * 4 + off, dur, SYNTH_LEAD, n(p), 124)

    return Piece(4, [l0, l1, l2, l3, l4], on=1, fade=380, lead=0, bpm=120)


def underpass_motorik():
    """Cassette 5: Sodium Motorik — hypnotic Krautrock tunnel drive (4/4, 120 BPM, G minor, 56 bars).
    Once-only instrument: glowing cavernous CHOIR_OSC swell in C (bars 36..43)."""
    bars_n = 56
    beats = bars_n * 4

    A_prog = [
        ("G2", ["G3", "Bb3", "D4"]),
        ("G2", ["G3", "Bb3", "D4"]),
        ("F2", ["A3", "C4", "F4"]),
        ("Eb2", ["G3", "Bb3", "Eb4"]),
        ("G2", ["G3", "Bb3", "D4"]),
        ("C2", ["G3", "C4", "Eb4"]),
        ("Eb2", ["G3", "Bb3", "Eb4"]),
        ("D2", ["A3", "D4", "F#4"]),
    ]
    B_prog = [
        ("Eb2", ["G3", "Bb3", "Eb4"]),
        ("F2", ["A3", "C4", "F4"]),
        ("Bb1", ["F3", "Bb3", "D4"]),
        ("Bb1", ["F3", "Bb3", "D4"]),
        ("C2", ["G3", "C4", "Eb4"]),
        ("Eb2", ["G3", "Bb3", "Eb4"]),
        ("D2", ["A3", "D4", "F#4"]),
        ("D2", ["A3", "D4", "F#4"]),
    ]
    # C (Breath): sodium tunnel descent G -> F -> Eb -> D -> C -> Bb -> A -> D
    C_prog = [
        ("G2", ["G3", "Bb3", "D4"]),
        ("F2", ["A3", "C4", "F4"]),
        ("Eb2", ["G3", "Bb3", "Eb4"]),
        ("D2", ["A3", "D4", "F#4"]),
        ("C2", ["G3", "C4", "Eb4"]),
        ("Bb1", ["F3", "Bb3", "D4"]),
        ("C2", ["G3", "C4", "Eb4"]),
        ("D2", ["A3", "D4", "F#4"]),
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

        # Layer 0 (Stand): steady hypnotic quarter-note organ drone
        l0.chord(b, 3.85, ORGAN_SURF, [n(ch[0]), n(ch[2])], 62 if not is_breath else 50)

        # Layer 1 (Roll): relentless motorik 8th-note ACID_BASS + warm pad
        if is_breath:
            l1.add(b, 3.8, SUB_BASS, n(bass), 156)
            l1.chord(b, 3.85, WARM_PAD, [n(x) for x in ch], 64)
        else:
            for e in range(8):
                l1.add(b + e * 0.5, 0.38, ACID_BASS, n(bass) + (12 if e == 7 else 0),
                       154 if e % 2 == 0 else 128)
            l1.chord(b, 3.85, WARM_PAD, [n(x) for x in ch], 74 if not is_b else 82)

        # Layer 2 (Cruise): classic Krautrock motorik beat (kick 1,2.5,3,3.5; snare 2,4)
        if is_breath:
            if i >= 42:
                for e in range(8):
                    l2.add(b + e * 0.5, 0.25, SNARE, 60, 72 + (i - 42) * 32 + e * 6)
            else:
                for q in range(4):
                    l2.add(b + q, 0.12, HAT, 66, 46)
        elif not is_intro:
            for off in (0.0, 1.5, 2.0, 2.5, 3.5):
                l2.add(b + off, 0.36, KICK, 46, 166 if off in (0.0, 2.0) else 134)
            l2.add(b + 1.0, 0.34, SNARE, 62, 146)
            l2.add(b + 3.0, 0.34, SNARE, 62, 148)
            for s in range(8):
                l2.add(b + s * 0.5, 0.11, HAT, 72 if s % 2 == 0 else 66, 62 if s % 2 == 0 else 44)
        else:
            l2.add(b, 0.36, KICK, 46, 148)
            l2.add(b + 2.0, 0.36, KICK, 46, 144)

        # Layer 4 (Overdrive): crisp 8th arp + high synth drone
        if not is_intro and not is_breath:
            for s in range(8):
                l4.add(b + s * 0.5, 0.3, ARP_PLUCK, n(ch[s % 3]) + 12, 66)
            if i % 2 == 0:
                l4.add(b, 3.7, SYNTH_LEAD, n(ch[2]) + 12, 68)

    def add_A(bar0, lifted=False):
        b0 = bar0 * 4
        mel = [
            (0.0, 2.0, "D5"), (2.0, 1.0, "G5"), (3.0, 1.0, "Bb5"),
            (4.0, 1.5, "G5"), (5.5, 1.0, "D5"), (6.5, 1.5, "G5"),
            (8.0, 2.0, "A5"), (10.0, 2.0, "F5"),
            (12.0, 2.0, "G5"), (14.0, 2.0, "Eb5"),
            (16.0, 1.5, "Bb5"), (17.5, 0.5, "A5"), (18.0, 2.0, "G5"),
            (20.0, 2.0, "C6"), (22.0, 2.0, "G5"),
            (24.0, 2.0, "Bb5"), (26.0, 2.0, "G5"),
            (28.0, 3.2, "F#5"),
        ]
        inst = SYNTH_LEAD if lifted else ORGAN_SURF
        for off, dur, p in mel:
            l3.add(b0 + off, dur, inst, n(p), 126, flags=NOTE_OCTAVE_OD)

    def add_B(bar0, climax=False):
        b0 = bar0 * 4
        mel = [
            (0.0, 2.0, "Bb5"), (2.0, 2.0, "G5"),
            (4.0, 2.0, "C6"), (6.0, 2.0, "A5"),
            (8.0, 2.5, "D6"), (10.5, 1.5, "Bb5"),
            (12.0, 2.5, "F5"), (14.5, 1.5, "Bb5"),
            (16.0, 2.0, "C6"), (18.0, 2.0, "G5"),
            (20.0, 2.0, "Bb5"), (22.0, 2.0, "Eb5"),
            (24.0, 2.5, "A5"), (26.5, 1.5, "F#5"),
            (28.0, 3.2, "D5"),
        ]
        for off, dur, p in mel:
            l3.add(b0 + off, dur, SYNTH_LEAD, n(p), 132, flags=NOTE_OCTAVE_OD)
            if climax:
                l3.add(b0 + off, dur, ORGAN_SURF, n(p) - 12, 80)

    add_A(4, False)
    add_A(12, True)
    add_B(20, False)
    add_A(28, False)

    # Section C (bars 36..43): THE BREATH — cavernous CHOIR_OSC tunnel chant (appears ONLY here!)
    c_choir = [
        (0.0, 3.7, ["D5", "G5"]), (4.0, 3.7, ["C5", "F5"]),
        (8.0, 3.7, ["Bb4", "Eb5"]), (12.0, 3.7, ["A4", "D5"]),
        (16.0, 3.7, ["G4", "C5"]), (20.0, 3.7, ["F4", "Bb4"]),
        (24.0, 3.7, ["G4", "C5"]), (28.0, 3.7, ["A4", "F#5"]),
    ]
    for off, dur, ps in c_choir:
        l3.chord(36 * 4 + off, dur, CHOIR_OSC, [n(x) for x in ps], 108)

    add_B(44, True)
    for off, dur, p in ((0.0, 2.0, "C6"), (2.0, 2.0, "G5"), (4.0, 2.0, "Bb5"),
                        (6.0, 2.0, "Eb5"), (8.0, 3.0, "F#5"), (12.0, 3.2, "G5")):
        l3.add(52 * 4 + off, dur, SYNTH_LEAD, n(p), 124)

    return Piece(5, [l0, l1, l2, l3, l4], on=1, fade=380, lead=0, bpm=120)


def steel_harbour():
    """Cassette 6: Iron Cranes — heavy half-time harbour dub-groove (4/4, 120 BPM, E minor, 56 bars).
    Once-only instrument: echoing GLASS_BELL gantry chimes in C (bars 36..43)."""
    bars_n = 56
    beats = bars_n * 4

    A_prog = [
        ("E2", ["E3", "G3", "B3"]),
        ("E2", ["E3", "B3", "E4"]),
        ("C2", ["G3", "C4", "E4"]),
        ("D2", ["A3", "D4", "F#4"]),
        ("E2", ["E3", "G3", "B3"]),
        ("A2", ["A3", "C4", "E4"]),
        ("C2", ["G3", "C4", "E4"]),
        ("B1", ["F#3", "B3", "D#4"]),
    ]
    B_prog = [
        ("C2", ["G3", "C4", "E4"]),
        ("D2", ["A3", "D4", "F#4"]),
        ("B1", ["F#3", "B3", "D4"]),
        ("E2", ["E3", "G3", "B3"]),
        ("A2", ["A3", "C4", "E4"]),
        ("D2", ["A3", "D4", "F#4"]),
        ("G2", ["G3", "B3", "D4"]),
        ("B1", ["F#3", "B3", "D#4"]),
    ]
    # C (Breath): dub bass walks E -> D -> C -> B -> A -> G -> F# -> B
    C_prog = [
        ("E2", ["E3", "G3", "B3"]),
        ("D2", ["A3", "D4", "F#4"]),
        ("C2", ["G3", "C4", "E4"]),
        ("B1", ["F#3", "B3", "D4"]),
        ("A1", ["A3", "C4", "E4"]),
        ("G1", ["G3", "B3", "D4"]),
        ("A1", ["A3", "C4", "E4"]),
        ("B1", ["F#3", "B3", "D#4"]),
    ]
    Intro_prog = [A_prog[0], A_prog[1], A_prog[2], A_prog[7]]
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

        # Layer 0 (Stand): steel-cable polyrhythmic pluck (every 1.5 beats = 3-over-4 tension!)
        if is_breath:
            l0.add(b, 1.5, ARP_PLUCK, n(ch[0]) + 12, 68)
        else:
            for k, off in enumerate((0.0, 1.5, 3.0)):
                l0.add(b + off, 0.55, ARP_PLUCK, n(ch[k % 3]) + 12, 86 if k == 0 else 72)

        # Layer 1 (Roll): massive half-time sub/analog dub bass + dark organ chords
        if is_breath:
            l1.add(b, 3.7, SUB_BASS, n(bass), 160)
            l1.chord(b, 3.6, WARM_PAD, [n(ch[0]), n(ch[2])], 56)
        else:
            l1.add(b, 1.4, ANALOG_BASS, n(bass), 174)
            l1.add(b + 1.5, 0.85, ANALOG_BASS, n(bass), 146)
            l1.add(b + 2.5, 1.2, ANALOG_BASS, n(bass) + 7, 152)
            l1.chord(b + 2.0, 1.6, ORGAN_SURF, [n(x) for x in ch], 74 if not is_b else 82)

        # Layer 2 (Cruise): HALF-TIME heavy crane stomp (kick 1 & 2.5, huge snare on 3!)
        if is_breath:
            l2.add(b + 2.0, 0.2, RIM_CLAVE, 72, 92)
            if i % 2 == 1:
                l2.add(b + 3.5, 0.16, RIM_CLAVE, 72, 66)
        elif not is_intro:
            l2.add(b, 0.48, KICK, 42, 184)
            l2.add(b + 1.5, 0.36, KICK, 42, 146)
            l2.add(b + 2.0, 0.45, SNARE, 56, 162)
            l2.add(b + 3.5, 0.2, RIM_CLAVE, 74, 114)
            for s in range(8):
                l2.add(b + s * 0.5, 0.14, HAT, 70 if s == 4 else 64, 62 if s % 2 == 0 else 40)
        else:
            l2.add(b, 0.44, KICK, 42, 156)
            l2.add(b + 2.0, 0.2, RIM_CLAVE, 74, 102)

        # Layer 4 (Overdrive): industrial brass power octaves + rhythmic arp
        if not is_intro and not is_breath:
            for s in range(4):
                l4.add(b + s, 0.45, ARP_PLUCK, n(ch[s % 3]) + 12, 72)
            l4.add(b, 3.5, CHOIR_OSC, n(ch[2]) + 12, 70)

    def add_A(bar0, lifted=False):
        b0 = bar0 * 4
        mel = [
            (0.0, 1.5, "B4"), (1.5, 0.5, "E5"), (2.0, 2.0, "G5"),
            (4.0, 2.0, "E5"), (6.0, 2.0, "B4"),
            (8.0, 1.5, "C5"), (9.5, 0.5, "E5"), (10.0, 2.0, "G5"),
            (12.0, 3.0, "F#5"),
            (16.0, 1.5, "E5"), (17.5, 0.5, "G5"), (18.0, 2.0, "B5"),
            (20.0, 2.0, "C6"), (22.0, 2.0, "A5"),
            (24.0, 2.0, "G5"), (26.0, 2.0, "E5"),
            (28.0, 3.2, "F#5"),
        ]
        for off, dur, p in mel:
            l3.add(b0 + off, dur, BRASS_LEAD, n(p), 132 if lifted else 122, flags=NOTE_OCTAVE_OD)

    def add_B(bar0, climax=False):
        b0 = bar0 * 4
        mel = [
            (0.0, 2.0, "G5"), (2.0, 2.0, "C6"),
            (4.0, 2.0, "A5"), (6.0, 2.0, "F#5"),
            (8.0, 2.0, "B5"), (10.0, 2.0, "F#5"),
            (12.0, 2.0, "G5"), (14.0, 2.0, "E5"),
            (16.0, 2.0, "A5"), (18.0, 2.0, "E5"),
            (20.0, 2.0, "F#5"), (22.0, 2.0, "D5"),
            (24.0, 2.0, "G5"), (26.0, 2.0, "B5"),
            (28.0, 3.2, "D#5"),
        ]
        for off, dur, p in mel:
            l3.add(b0 + off, dur, BRASS_LEAD, n(p), 134, flags=NOTE_OCTAVE_OD)
            if climax:
                l3.add(b0 + off, dur, SYNTH_LEAD, n(p), 88)

    add_A(4, False)
    add_A(12, True)
    add_B(20, False)
    add_A(28, False)

    # Section C (bars 36..43): THE BREATH — lonely GLASS_BELL crane chimes (appears ONLY here!)
    c_bells = [
        (0.0, 2.5, "B5"), (2.5, 1.5, "G5"),
        (4.0, 2.5, "A5"), (6.5, 1.5, "F#5"),
        (8.0, 2.5, "G5"), (10.5, 1.5, "E5"),
        (12.0, 3.2, "F#5"),
        (16.0, 2.0, "E5"), (18.0, 2.0, "C5"),
        (20.0, 2.0, "D5"), (22.0, 2.0, "B4"),
        (24.0, 2.0, "C5"), (26.0, 2.0, "E5"),
        (28.0, 3.2, "F#5"),
    ]
    for off, dur, p in c_bells:
        l3.add(36 * 4 + off, dur, GLASS_BELL, n(p), 118)

    add_B(44, True)
    for off, dur, p in ((0.0, 2.0, "A5"), (2.0, 2.0, "E5"), (4.0, 2.0, "G5"),
                        (6.0, 2.0, "C5"), (8.0, 2.5, "F#5"), (12.0, 3.2, "E5")):
        l3.add(52 * 4 + off, dur, BRASS_LEAD, n(p), 124)

    return Piece(6, [l0, l1, l2, l3, l4], on=1, fade=400, lead=0, bpm=120)


def flats_salt():
    """Cassette 7: Salt Mirror — hypnotic drum machine and ONE bass on the salt (E minor, 64 bars).
    Form: Intro(4) A(8) A'(8) B(8) A(8) C-Breath(8) B'(8) A(8) Turn(4).
    Once-only instrument: lonely starlight NYLON guitar solo in C (bars 36..43)."""
    bars_n = 64
    beats = bars_n * 4

    # (root, 8-step half-beat semitone bass pattern, mirage_pitch)
    A_bars = [
        ("E2", [0, 0, 12, 0, 7, 0, 10, 7], "B5"),
        ("E2", [0, 0, 12, 0, 7, 0, 5, 7], "G5"),
        ("C2", [0, 0, 12, 0, 7, 0, 12, 7], "E5"),
        ("D2", [0, 0, 12, 0, 7, 0, 10, 7], "A5"),
        ("E2", [0, 0, 12, 0, 7, 0, 10, 7], "G5"),
        ("G2", [0, 0, 12, 0, 7, 0, 5, 3], "B5"),
        ("C2", [0, 0, 12, 0, 7, 0, 12, 7], "E6"),
        ("B1", [0, 0, 12, 0, 7, 0, 10, 7], "D6"),
    ]
    # B: bass climbs out into G -> A -> C -> D -> E -> G -> A -> B open salt horizon!
    B_bars = [
        ("G2", [0, 7, 12, 7, 10, 7, 12, 7], "D6"),
        ("A2", [0, 7, 12, 7, 10, 7, 12, 7], "E6"),
        ("C2", [0, 7, 12, 7, 12, 7, 14, 12], "G5"),
        ("D2", [0, 7, 12, 7, 10, 7, 12, 7], "A5"),
        ("E2", [0, 12, 7, 12, 10, 7, 5, 7], "B5"),
        ("G2", [0, 12, 7, 12, 10, 7, 5, 3], "D6"),
        ("A2", [0, 7, 12, 7, 10, 7, 5, 7], "E6"),
        ("B1", [0, 7, 12, 7, 10, 7, 12, 7], "F#5"),
    ]
    # C (Breath): sparse meditative walking bass E -> D -> C -> B -> A -> G -> A -> B
    C_bars = [
        ("E2", [0], "B5"), ("D2", [0], "A5"), ("C2", [0], "G5"), ("B1", [0], "F#5"),
        ("A1", [0], "E5"), ("G1", [0], "D5"), ("A1", [0], "E5"), ("B1", [0], "F#5"),
    ]
    Intro_bars = [A_bars[0], A_bars[1], A_bars[0], A_bars[3]]
    Turn_bars = [A_bars[2], A_bars[3], A_bars[0], A_bars[7]]

    bars = Intro_bars + A_bars + A_bars + B_bars + A_bars + C_bars + B_bars + A_bars + Turn_bars
    assert len(bars) == bars_n

    l0 = Track(beats, again_beats=16)
    l1 = Track(beats, again_beats=16)
    l2 = Track(beats, again_beats=16)
    l3 = Track(beats, again_beats=16)
    l4 = Track(beats, again_beats=16)

    for i, (root, pat, mirage) in enumerate(bars):
        b = i * 4
        is_intro = i < 4
        is_breath = 36 <= i < 44
        is_a_prime = (12 <= i < 20) or (52 <= i < 60)
        is_b = (20 <= i < 28) or (44 <= i < 52)

        # Layer 0 (Stand): crisp hypnotic clock-tick offbeat hi-hat
        for q in range(4):
            l0.add(b + q + 0.5, 0.14, HAT, 68, 52 if not is_breath else 44)

        # Layer 1 (Roll): ONE hypnotic resonant ACID_BASS carrying the entire landscape
        if is_breath:
            l1.add(b, 3.6, ACID_BASS, n(root), 152)
        else:
            for s, semi in enumerate(pat):
                lift = 12 if (is_a_prime and s == 6) else 0
                l1.add(b + s * 0.5, 0.36, ACID_BASS, n(root) + semi + lift,
                       168 if s % 2 == 0 else 136)

        # Layer 2 (Cruise): spare crisp 808-style drum machine (drops to bare rim in C breath!)
        if is_breath:
            l2.add(b + 3.0, 0.16, RIM_CLAVE, 78, 84)
            if i >= 42:
                l2.add(b, 0.38, KICK, 44, 148)
        elif not is_intro:
            l2.add(b, 0.4, KICK, 44, 178)
            l2.add(b + 1.5, 0.32, KICK, 44, 138)
            l2.add(b + 2.0, 0.35, SNARE, 62, 134 if not is_b else 148)
            l2.add(b + 3.0, 0.18, RIM_CLAVE, 78, 118)
            if is_b:
                l2.add(b + 3.5, 0.25, KICK, 44, 128)
            for s in range(8):
                l2.add(b + s * 0.5, 0.12, HAT, 74 if s % 2 == 1 else 66,
                       66 if s % 2 == 1 else 42)
        else:
            l2.add(b, 0.38, KICK, 44, 154)
            l2.add(b + 3.0, 0.18, RIM_CLAVE, 78, 96)

        # Layer 3 (Fast): mirage bell & whistling synth reflections (except C = NYLON solo!)
        if not is_intro and not is_breath:
            l3.add(b + 0.5, 2.0, GLASS_BELL, n(mirage), 116, flags=NOTE_OCTAVE_OD)
            if is_b or is_a_prime:
                l3.add(b + 2.5, 1.3, SYNTH_LEAD, n(root) + 31, 108, flags=NOTE_OCTAVE_OD)
            else:
                l3.add(b + 2.5, 1.2, GLASS_BELL, n(root) + 31, 92)

        # Layer 4 (Overdrive): wide starlight choir horizon (drops to whisper in C breath)
        if not is_intro and not is_breath:
            l4.add(b, 3.7, CHOIR_OSC, n(root) + 24, 74)
            if is_b:
                l4.add(b + 2.0, 1.8, CHOIR_OSC, n(root) + 31, 68)

    # Section C (bars 36..43): THE BREATH — solitary starlight NYLON solo (appears ONLY here!)
    c_nylon = [
        (0.0, 2.0, "B4"), (2.0, 1.5, "G5"),
        (4.0, 2.0, "A4"), (6.0, 1.5, "F#5"),
        (8.0, 2.0, "G4"), (10.0, 1.5, "E5"),
        (12.0, 3.0, "F#4"),
        (16.0, 2.0, "E5"), (18.0, 1.5, "A5"),
        (20.0, 2.0, "D5"), (22.0, 1.5, "G5"),
        (24.0, 2.0, "E5"), (26.0, 1.5, "A5"),
        (28.0, 3.2, "F#5"),
    ]
    for off, dur, p in c_nylon:
        l3.add(36 * 4 + off, dur, NYLON, n(p), 118)

    return Piece(7, [l0, l1, l2, l3, l4], on=1, fade=400, lead=0, bpm=120)


def all_more_cassettes():
    return [city_neon(), underpass_motorik(), steel_harbour(), flats_salt()]
