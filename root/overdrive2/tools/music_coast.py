"""First-wave cassette pieces for OVERDRIVE 2 (full 56-64 bar song forms):
  1. MUSIC_COAST    — The Coast: slow warm twilight waltz (3/4, 120 BPM, A minor, 64 bars)
  2. MUSIC_CORNICHE — Night Road 104.5: warm analogue synthwave (4/4, 120 BPM, D minor, 56 bars)
  3. MUSIC_PORT     — Harbour Bossa: sodium-water bossa nova (4/4, 120 BPM, G major, 56 bars)

Each cassette uses a full multi-section form (Intro - A - A' - B - A - C(Breath) - B' - A)
with a whistleable main tune, contrasting B & C thoughts, a drop-out breath where
the bass walks elsewhere, and one featured instrument appearing only in C.
All pieces lock to 120 BPM so road lamps pass on the beat at 60 m/s, with zero
cross-layer minor-second clashes.
"""
from music_theme import (
    Piece, Track, n,
    ANALOG_BASS, SUB_BASS, WARM_PAD, RHODES, NYLON, SYNTH_LEAD,
    ARP_PLUCK, BRASS_LEAD, CHOIR_OSC, GLASS_BELL,
    KICK, SNARE, HAT, RIM_CLAVE, NOTE_OCTAVE_OD,
)


def coast_waltz():
    """Cassette 1: The Coast — warm twilight waltz over the sea (3/4, 120 BPM, A minor).
    64 bars x 3 beats = 192 beats (96 s).
    Form: Intro(4) A(8) A'(8) B(8) A(8) C-Breath(8) B'(8) A-Out(12).
    Once-only instrument: intimate Nylon guitar solo in C (bars 36..43)."""
    bars_n = 64
    beats = bars_n * 3  # 192 beats

    # Chord table: (bass, pad3, bell3) — strictly diatonic, zero minor-2nd clashes
    A_prog = [
        ("A2", ["A3", "C4", "E4"], ["E5", "C5", "A4"]),
        ("F2", ["A3", "C4", "F4"], ["F5", "C5", "A4"]),
        ("C3", ["G3", "C4", "E4"], ["E5", "G5", "C5"]),
        ("G2", ["G3", "B3", "D4"], ["D5", "G5", "B4"]),
        ("D2", ["A3", "D4", "F4"], ["F5", "D5", "A4"]),
        ("A2", ["A3", "C4", "E4"], ["E5", "C5", "A4"]),
        ("F2", ["A3", "C4", "F4"], ["A5", "F5", "C5"]),
        ("E2", ["G#3", "B3", "E4"], ["E5", "B4", "G#4"]),
    ]
    B_prog = [
        ("C3", ["G3", "C4", "E4"], ["G5", "E5", "C5"]),
        ("G2", ["G3", "B3", "D4"], ["G5", "D5", "B4"]),
        ("A2", ["A3", "C4", "E4"], ["A5", "E5", "C5"]),
        ("E2", ["G3", "B3", "E4"], ["G5", "E5", "B4"]),
        ("F2", ["A3", "C4", "F4"], ["A5", "F5", "C5"]),
        ("C3", ["G3", "C4", "E4"], ["G5", "E5", "C5"]),
        ("D2", ["A3", "D4", "F4"], ["F5", "D5", "A4"]),
        ("G2", ["G3", "B3", "D4"], ["G5", "D5", "B4"]),
    ]
    # C (Breath): bass walks down step-by-step A -> G -> F -> E -> D -> C -> B -> E
    C_prog = [
        ("A2", ["A3", "C4", "E4"], ["E5", "C5", "A4"]),
        ("G2", ["G3", "C4", "E4"], ["E5", "C5", "G4"]),
        ("F2", ["A3", "C4", "F4"], ["F5", "C5", "A4"]),
        ("E2", ["G3", "B3", "E4"], ["E5", "B4", "G4"]),
        ("D2", ["A3", "D4", "F4"], ["F5", "D5", "A4"]),
        ("C2", ["G3", "C4", "E4"], ["E5", "C5", "G4"]),
        ("B1", ["A3", "D4", "F4"], ["F5", "D5", "A4"]),
        ("E2", ["G#3", "B3", "E4"], ["E5", "B4", "G#4"]),
    ]
    Intro_prog = [
        ("A2", ["A3", "C4", "E4"], ["E5", "C5", "A4"]),
        ("F2", ["A3", "C4", "F4"], ["F5", "C5", "A4"]),
        ("D2", ["A3", "D4", "F4"], ["F5", "D5", "A4"]),
        ("E2", ["G#3", "B3", "E4"], ["E5", "B4", "G#4"]),
    ]
    Tail_prog = [
        ("F2", ["A3", "C4", "F4"], ["F5", "C5", "A4"]),
        ("G2", ["G3", "B3", "D4"], ["G5", "D5", "B4"]),
        ("A2", ["A3", "C4", "E4"], ["E5", "C5", "A4"]),
        ("E2", ["G#3", "B3", "E4"], ["E5", "B4", "G#4"]),
    ]

    # Full 64-bar sequence: Intro(4) + A(8) + A'(8) + B(8) + A(8) + C(8) + B'(8) + A(8) + Tail(4)
    bars = Intro_prog + A_prog + A_prog + B_prog + A_prog + C_prog + B_prog + A_prog + Tail_prog
    assert len(bars) == bars_n

    l0 = Track(beats, again_beats=12)  # Loop back to bar 4 (start of A) after full song!
    l1 = Track(beats, again_beats=12)
    l2 = Track(beats, again_beats=12)
    l3 = Track(beats, again_beats=12)
    l4 = Track(beats, again_beats=12)

    for i, (bass, pad, arp) in enumerate(bars):
        b = i * 3
        is_intro = i < 4
        is_breath = 36 <= i < 44
        is_b = (20 <= i < 28) or (44 <= i < 52)
        is_tail = i >= 60

        # Layer 0 (Stand): intimate warm Rhodes waltz accompaniment
        l0.add(b, 1.9, RHODES, n(pad[0]), 86 if not is_breath else 74)
        if not is_breath:
            l0.add(b + 1.0, 1.0, RHODES, n(pad[2]), 66)
            l0.add(b + 2.0, 0.9, RHODES, n(pad[1]), 60)
        else:
            l0.add(b + 1.5, 1.3, RHODES, n(pad[2]), 54)

        # Layer 1 (Roll): warm bass (walks melodically in B and C!) + pad
        if is_breath:
            # Breath: bass walks slowly in whole-bar dotted halves, pad very airy
            l1.add(b, 2.8, SUB_BASS, n(bass), 146)
            l1.chord(b, 2.85, WARM_PAD, [n(pad[0]), n(pad[2])], 60)
        elif is_b:
            # B section: lyrical walking waltz bass (root - 3rd/5th - approach)
            l1.add(b, 1.0, SUB_BASS, n(bass), 162)
            l1.add(b + 1.0, 0.95, SUB_BASS, n(bass) + 7, 134)
            l1.add(b + 2.0, 0.9, SUB_BASS, n(bass) + 12, 126)
            l1.chord(b, 2.85, WARM_PAD, [n(x) for x in pad], 84)
        else:
            l1.add(b, 1.9, SUB_BASS, n(bass), 164 if not is_intro else 138)
            if not is_intro:
                l1.add(b + 2.0, 0.85, SUB_BASS, n(bass) + 7, 118)
            l1.chord(b, 2.85, WARM_PAD, [n(x) for x in pad], 76 if is_intro else 82)

        # Layer 2 (Cruise): brushed 3/4 waltz drums — drop out in intro & C breath!
        if not is_intro and not is_breath:
            l2.add(b, 0.4, KICK, 48, 152)
            l2.add(b + 1.0, 0.25, RIM_CLAVE, 74, 96 if not is_b else 108)
            l2.add(b + 2.0, 0.3, SNARE, 60, 82 if not is_b else 94)
            for sub in (0.0, 0.5, 1.0, 1.5, 2.0, 2.5):
                l2.add(b + sub, 0.14, HAT, 72 if sub in (1.0, 2.0) else 66,
                       64 if sub % 1.0 == 0 else 40)
        elif is_breath and i >= 42:
            # Gentle rim pulse announcing the return from the breath
            l2.add(b + 1.0, 0.22, RIM_CLAVE, 74, 72)
            l2.add(b + 2.0, 0.22, RIM_CLAVE, 74, 82)

        # Layer 4 (Overdrive): twinkling horizon bells + warm choir counter (silence in breath)
        if not is_intro and not is_breath and not is_tail:
            for k in range(6):
                l4.add(b + k * 0.5, 0.45, GLASS_BELL, n(arp[k % 3]), 62 if k % 3 == 0 else 44)
            l4.add(b, 2.75, CHOIR_OSC, n(pad[2]) + 12, 72 if not is_b else 82)
        elif is_breath:
            # Faint distant choir sigh on odd bars
            if i % 2 == 0:
                l4.add(b, 2.8, CHOIR_OSC, n(pad[2]) + 12, 52)

    # Signature whistleable Coast melody helper (placed at bar offset `bar0`)
    def add_A_mel(bar0, lifted=False):
        b0 = bar0 * 3
        mel = [
            (0.0, 1.5, "E5", 132), (1.5, 0.5, "A5", 126), (2.0, 1.0, "G5", 122),
            (3.0, 2.0, "F5", 134), (5.0, 1.0, "C5", 118),
            (6.0, 1.5, "E5", 132), (7.5, 0.5, "G5", 126), (8.0, 1.0, "E5", 122),
            (9.0, 2.5, "D5", 128),
            (12.0, 1.5, "F5", 132), (13.5, 0.5, "D5", 124), (14.0, 1.0, "A5", 126),
            (15.0, 2.0, "C5", 130), (17.0, 1.0, "E5", 122),
            (18.0, 2.0, "A5", 138), (20.0, 1.0, "F5", 124),
            (21.0, 2.6, "E5", 134),
        ]
        if lifted:
            # A' variation: soars to C6 in bars 4..7!
            mel = mel[:9] + [
                (12.0, 1.5, "A5", 136), (13.5, 0.5, "F5", 126), (14.0, 1.0, "A5", 130),
                (15.0, 1.5, "C6", 140), (16.5, 1.5, "A5", 128),
                (18.0, 2.0, "A5", 138), (20.0, 1.0, "F5", 126),
                (21.0, 2.6, "E5", 134),
            ]
        for off, dur, p, ld in mel:
            l3.add(b0 + off, dur, SYNTH_LEAD, n(p), ld, flags=NOTE_OCTAVE_OD)
            if off % 3.0 == 0.0:
                l3.add(b0 + off + 0.5, min(dur, 1.3), RHODES, n(p) - 12, ld * 44 // 100)

    # Contrasting B melody (bright C-major sea-gold terrace)
    def add_B_mel(bar0, climax=False):
        b0 = bar0 * 3
        mel = [
            (0.0, 1.5, "G5", 136), (1.5, 0.5, "C6", 134), (2.0, 1.0, "G5", 126),
            (3.0, 2.0, "B5", 134), (5.0, 1.0, "G5", 122),
            (6.0, 1.5, "A5", 136), (7.5, 0.5, "C6", 134), (8.0, 1.0, "A5", 126),
            (9.0, 2.4, "G5", 130),
            (12.0, 1.5, "A5", 136), (13.5, 0.5, "F5", 126), (14.0, 1.0, "C6", 138),
            (15.0, 2.0, "G5", 134), (17.0, 1.0, "E5", 122),
            (18.0, 2.0, "F5", 132), (20.0, 1.0, "A5", 128),
            (21.0, 2.6, "G5", 136),
        ]
        inst = BRASS_LEAD if climax else SYNTH_LEAD
        for off, dur, p, ld in mel:
            l3.add(b0 + off, dur, inst, n(p), ld, flags=NOTE_OCTAVE_OD)
            if climax and off % 3.0 == 0.0:
                l3.add(b0 + off, dur, SYNTH_LEAD, n(p), ld * 70 // 100)

    # Intro shimmer (bars 0..3): gentle dusk call on Rhodes
    for off, dur, p in ((0.0, 2.5, "E5"), (3.0, 2.5, "C5"), (6.0, 2.5, "D5"), (9.0, 2.5, "E5")):
        l3.add(off, dur, RHODES, n(p), 96)

    add_A_mel(4, lifted=False)
    add_A_mel(12, lifted=True)
    add_B_mel(20, climax=False)
    add_A_mel(28, lifted=False)

    # Section C (bars 36..43): THE BREATH — intimate Nylon guitar solo (appears ONLY here!)
    c_nylon = [
        (0.0, 1.5, "E5"), (1.5, 0.5, "C5"), (2.0, 1.0, "A4"),
        (3.0, 2.0, "E5"), (5.0, 1.0, "C5"),
        (6.0, 1.5, "F5"), (7.5, 0.5, "C5"), (8.0, 1.0, "A4"),
        (9.0, 2.5, "B4"),
        (12.0, 1.5, "D5"), (13.5, 0.5, "F5"), (14.0, 1.0, "A5"),
        (15.0, 2.0, "G5"), (17.0, 1.0, "E5"),
        (18.0, 2.0, "F5"), (20.0, 1.0, "D5"),
        (21.0, 2.6, "E5"),
    ]
    for off, dur, p in c_nylon:
        l3.add(36 * 3 + off, dur, NYLON, n(p), 124)

    add_B_mel(44, climax=True)
    add_A_mel(52, lifted=True)

    # Warm 4-bar turnaround (bars 60..63) leading cleanly back to bar 4
    for off, dur, p in ((0.0, 2.5, "F5"), (3.0, 2.5, "G5"), (6.0, 2.5, "A5"), (9.0, 2.5, "E5")):
        l3.add(60 * 3 + off, dur, SYNTH_LEAD, n(p), 122)

    return Piece(1, [l0, l1, l2, l3, l4], on=1, fade=420, lead=0, bpm=120)


def corniche_synthwave():
    """Cassette 2: Night Road 104.5 — warm analogue synthwave (4/4, 120 BPM, D minor).
    56 bars x 4 beats = 224 beats (112 s).
    Form: Intro(4) A(8) A'(8) B(8) A(8) C-Breath(8) B'(8) Turn(4).
    Once-only instrument: crystalline Glass Bell nocturne in C (bars 36..43)."""
    bars_n = 56
    beats = bars_n * 4  # 224 beats

    A_prog = [
        ("D2", ["D3", "F3", "A3"], ["D4", "A4", "F4", "A4"]),
        ("Bb1", ["D3", "F3", "Bb3"], ["D4", "Bb4", "F4", "Bb4"]),
        ("F2", ["C3", "F3", "A3"], ["C4", "A4", "F4", "A4"]),
        ("C2", ["C3", "E3", "G3"], ["C4", "G4", "E4", "G4"]),
        ("D2", ["D3", "F3", "A3"], ["D4", "A4", "F4", "A4"]),
        ("Bb1", ["D3", "F3", "Bb3"], ["D4", "Bb4", "F4", "Bb4"]),
        ("G2", ["D3", "G3", "Bb3"], ["D4", "Bb4", "G4", "Bb4"]),
        ("A2", ["E3", "A3", "C#4"], ["E4", "A4", "C#5", "A4"]),
    ]
    B_prog = [
        ("Bb1", ["D3", "F3", "Bb3"], ["F4", "Bb4", "D5", "Bb4"]),
        ("C2", ["C3", "E3", "G3"], ["G4", "C5", "E5", "C5"]),
        ("D2", ["D3", "F3", "A3"], ["A4", "D5", "F5", "D5"]),
        ("A2", ["C3", "E3", "A3"], ["E4", "A4", "C5", "A4"]),
        ("Bb1", ["D3", "F3", "Bb3"], ["F4", "Bb4", "D5", "Bb4"]),
        ("C2", ["C3", "E3", "G3"], ["G4", "C5", "E5", "C5"]),
        ("D2", ["D3", "F3", "A3"], ["D4", "F4", "A4", "D5"]),
        ("A2", ["E3", "A3", "C#4"], ["E4", "A4", "C#5", "E5"]),
    ]
    # C (Breath): bass walks down D -> C -> Bb -> A -> G -> F -> E -> A
    C_prog = [
        ("D2", ["D3", "F3", "A3"], ["D4", "F4", "A4", "D5"]),
        ("C2", ["C3", "E3", "A3"], ["E4", "A4", "C5", "A4"]),
        ("Bb1", ["D3", "F3", "Bb3"], ["D4", "F4", "Bb4", "F4"]),
        ("A1", ["C3", "E3", "A3"], ["E4", "A4", "C5", "A4"]),
        ("G2", ["D3", "G3", "Bb3"], ["D4", "G4", "Bb4", "G4"]),
        ("F2", ["C3", "F3", "A3"], ["C4", "F4", "A4", "F4"]),
        ("G2", ["D3", "G3", "Bb3"], ["D4", "G4", "Bb4", "D5"]),
        ("A2", ["E3", "A3", "C#4"], ["E4", "A4", "C#5", "A4"]),
    ]
    Intro_prog = [
        ("D2", ["D3", "F3", "A3"], ["D4", "A4", "F4", "A4"]),
        ("D2", ["D3", "F3", "A3"], ["D4", "A4", "F4", "A4"]),
        ("Bb1", ["D3", "F3", "Bb3"], ["D4", "Bb4", "F4", "Bb4"]),
        ("C2", ["C3", "E3", "G3"], ["C4", "G4", "E4", "G4"]),
    ]
    Turn_prog = [
        ("Bb1", ["D3", "F3", "Bb3"], ["D4", "F4", "Bb4", "F4"]),
        ("C2", ["C3", "E3", "G3"], ["C4", "E4", "G4", "E4"]),
        ("D2", ["D3", "F3", "A3"], ["D4", "F4", "A4", "D5"]),
        ("A2", ["E3", "A3", "C#4"], ["E4", "A4", "C#5", "A4"]),
    ]

    bars = Intro_prog + A_prog + A_prog + B_prog + A_prog + C_prog + B_prog + Turn_prog
    assert len(bars) == bars_n

    l0 = Track(beats, again_beats=16)
    l1 = Track(beats, again_beats=16)
    l2 = Track(beats, again_beats=16)
    l3 = Track(beats, again_beats=16)
    l4 = Track(beats, again_beats=16)

    for i, (bass, pad, arp) in enumerate(bars):
        b = i * 4
        is_intro = i < 4
        is_breath = 36 <= i < 44
        is_b = (20 <= i < 28) or (44 <= i < 52)

        # Layer 0 (Stand): gentle pulsing Rhodes tape arp
        for q in range(4):
            if is_breath and q in (1, 3):
                continue
            l0.add(b + q, 0.78, RHODES, n(arp[q % 4]), 76 if q == 0 else 56)

        # Layer 1 (Roll): iconic driving 8th-note Juno bass + warm pad (sub-pedals in C breath!)
        if is_breath:
            l1.add(b, 3.7, SUB_BASS, n(bass), 156)
            l1.chord(b, 3.85, WARM_PAD, [n(x) + 12 for x in pad], 66)
        else:
            for e in range(8):
                oct_up = 12 if (e in (3, 7)) else 0
                l1.add(b + e * 0.5, 0.42, ANALOG_BASS, n(bass) + oct_up,
                       152 if e % 2 == 0 else 128)
            l1.chord(b, 3.85, WARM_PAD, [n(x) + 12 for x in pad], 74 if not is_b else 82)

        # Layer 2 (Cruise): punchy synthwave drums — drop out in intro(0..1) and C breath!
        if is_breath:
            if i >= 42:
                # Snare build out of the breath back into B'
                for q in range(4):
                    l2.add(b + q, 0.35, SNARE, 60, 88 + (i - 42) * 28 + q * 8)
            else:
                l2.add(b, 0.4, KICK, 46, 118)
        elif is_intro and i < 2:
            for q in range(4):
                l2.add(b + q, 0.14, HAT, 70, 52)
        else:
            for q in range(4):
                l2.add(b + q, 0.42, KICK, 46, 174)
            l2.add(b + 1.0, 0.42, SNARE, 60, 146)
            l2.add(b + 3.0, 0.42, SNARE, 60, 150)
            if i % 4 == 3:
                l2.add(b + 3.5, 0.35, SNARE, 58, 118)
            for s in range(8):
                l2.add(b + s * 0.5, 0.12, HAT, 74 if s % 2 == 1 else 68, 70 if s % 2 == 1 else 46)

        # Layer 4 (Overdrive): sparkling arp + poly-brass counter (drops to pad shimmer in breath)
        if not is_breath and not is_intro:
            for s in range(8):
                l4.add(b + s * 0.5, 0.32, ARP_PLUCK, n(arp[s % 4]) + 12, 70 if s % 2 == 0 else 52)
            if i % 2 == 0:
                l4.add(b, 3.6, BRASS_LEAD, n(pad[2]) + 12, 82 if is_b else 72)

    def add_A_mel(bar0, lifted=False):
        b0 = bar0 * 4
        mel = [
            (0.0, 1.5, "A5", 136), (1.5, 0.5, "G5", 124), (2.0, 1.0, "F5", 132), (3.0, 1.0, "A5", 126),
            (4.0, 2.5, "F5", 136), (6.5, 0.5, "D5", 122), (7.0, 1.0, "F5", 126),
            (8.0, 1.5, "A5", 136), (9.5, 0.5, "G5", 124), (10.0, 1.0, "F5", 130), (11.0, 1.0, "C5", 124),
            (12.0, 3.0, "G5", 136),
            (16.0, 1.5, "A5", 138), (17.5, 0.5, "C6", 132), (18.0, 1.0, "A5", 128), (19.0, 1.0, "F5", 124),
            (20.0, 2.0, "D5", 132), (22.0, 1.0, "F5", 126), (23.0, 1.0, "Bb5", 136),
            (24.0, 2.0, "G5", 134), (26.0, 1.0, "Bb5", 132), (27.0, 1.0, "G5", 124),
            (28.0, 3.2, "A5", 138),
        ]
        for off, dur, p, ld in mel:
            l3.add(b0 + off, dur, SYNTH_LEAD, n(p), ld, flags=NOTE_OCTAVE_OD)
            if lifted and off in (0.0, 16.0, 24.0):
                l3.add(b0 + off, dur, BRASS_LEAD, n(p) - 12, 74)

    def add_B_mel(bar0, climax=False):
        b0 = bar0 * 4
        mel = [
            (0.0, 1.5, "D6", 142), (1.5, 0.5, "C6", 132), (2.0, 1.0, "Bb5", 136), (3.0, 1.0, "G5", 128),
            (4.0, 2.0, "G5", 136), (6.0, 1.0, "C6", 136), (7.0, 1.0, "G5", 126),
            (8.0, 1.5, "A5", 140), (9.5, 0.5, "G5", 128), (10.0, 1.0, "F5", 134), (11.0, 1.0, "D5", 126),
            (12.0, 3.0, "E5", 134),
            (16.0, 1.5, "F5", 134), (17.5, 0.5, "G5", 132), (18.0, 1.0, "Bb5", 138), (19.0, 1.0, "F5", 126),
            (20.0, 1.5, "G5", 136), (21.5, 0.5, "A5", 132), (22.0, 1.0, "C6", 140), (23.0, 1.0, "G5", 126),
            (24.0, 2.5, "A5", 140), (26.5, 1.5, "F5", 128),
            (28.0, 3.2, "E5", 134),
        ]
        for off, dur, p, ld in mel:
            l3.add(b0 + off, dur, SYNTH_LEAD, n(p), ld, flags=NOTE_OCTAVE_OD)
            if climax:
                l3.add(b0 + off, dur, BRASS_LEAD, n(p) - 12, 78)

    add_A_mel(4, lifted=False)
    add_A_mel(12, lifted=True)
    add_B_mel(20, climax=False)
    add_A_mel(28, lifted=False)

    # Section C (bars 36..43): THE BREATH — solo crystalline Glass Bell nocturne (appears ONLY here!)
    c_bells = [
        (0.0, 2.0, "A5"), (2.0, 1.5, "F5"), (3.5, 0.5, "D5"),
        (4.0, 2.5, "A5"), (6.5, 1.5, "E5"),
        (8.0, 2.0, "F5"), (10.0, 1.5, "D5"), (11.5, 0.5, "Bb5"),
        (12.0, 3.0, "A5"),
        (16.0, 2.0, "Bb5"), (18.0, 1.5, "G5"), (19.5, 0.5, "D5"),
        (20.0, 2.5, "A5"), (22.5, 1.5, "F5"),
        (24.0, 2.0, "G5"), (26.0, 2.0, "Bb5"),
        (28.0, 3.2, "A5"),
    ]
    for off, dur, p in c_bells:
        l3.add(36 * 4 + off, dur, GLASS_BELL, n(p), 124)

    add_B_mel(44, climax=True)
    # Turnaround bars 52..55
    for off, dur, p in ((0.0, 2.0, "F5"), (2.0, 2.0, "D5"), (4.0, 2.0, "G5"),
                        (6.0, 2.0, "E5"), (8.0, 3.0, "A5"), (12.0, 3.2, "E5")):
        l3.add(52 * 4 + off, dur, SYNTH_LEAD, n(p), 124)

    return Piece(2, [l0, l1, l2, l3, l4], on=1, fade=380, lead=0, bpm=120)


def port_bossa():
    """Cassette 3: Harbour Bossa — warm twilight bossa nova (4/4, 120 BPM, G major).
    56 bars x 4 beats = 224 beats (112 s).
    Form: Intro(4) A(8) A'(8) B(8) A(8) C-Breath(8) B'(8) Turn(4).
    Once-only instrument: warm muted Brass Lead flugelhorn solo in C (bars 36..43)."""
    bars_n = 56
    beats = bars_n * 4

    A_prog = [
        ("G2", ["G3", "B3", "D4", "E4"]),
        ("G2", ["G3", "B3", "D4", "E4"]),
        ("A2", ["G3", "C4", "E4", "A4"]),
        ("D2", ["F#3", "C4", "E4", "A4"]),
        ("B2", ["A3", "D4", "F#4"]),
        ("E2", ["G3", "B3", "D4", "E4"]),
        ("A2", ["G3", "C4", "E4"]),
        ("D2", ["F#3", "C4", "E4"]),
    ]
    B_prog = [
        ("C3", ["G3", "A3", "D4", "E4"]),
        ("C3", ["G3", "A3", "Eb4"]),
        ("B2", ["A3", "D4", "F#4"]),
        ("E2", ["G#3", "B3", "D4", "E4"]),
        ("A2", ["G3", "C4", "E4"]),
        ("D2", ["F#3", "C4", "E4"]),
        ("G2", ["G3", "B3", "D4", "E4"]),
        ("D2", ["F#3", "C4", "E4"]),
    ]
    # C (Breath): bass walks down G -> F# -> E -> D -> C -> B -> A -> D
    C_prog = [
        ("G2", ["G3", "B3", "D4"]),
        ("F#2", ["A3", "D4", "F#4"]),
        ("E2", ["G3", "B3", "E4"]),
        ("D2", ["A3", "D4", "F#4"]),
        ("C2", ["G3", "C4", "E4"]),
        ("B1", ["A3", "D4", "F#4"]),
        ("A1", ["G3", "C4", "E4"]),
        ("D2", ["F#3", "C4", "E4"]),
    ]
    Intro_prog = [
        ("G2", ["G3", "B3", "D4", "E4"]),
        ("E2", ["G3", "B3", "D4", "E4"]),
        ("A2", ["G3", "C4", "E4"]),
        ("D2", ["F#3", "C4", "E4"]),
    ]
    Turn_prog = [
        ("C3", ["G3", "A3", "D4", "E4"]),
        ("A2", ["G3", "C4", "E4"]),
        ("D2", ["F#3", "C4", "E4"]),
        ("G2", ["G3", "B3", "D4", "E4"]),
    ]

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

        # Layer 0 (Stand): syncopated nylon bossa comp (sparse single chords in C breath)
        if is_breath:
            l0.chord(b, 1.8, NYLON, [n(x) for x in ch[:3]], 78, spread=0.05)
        else:
            for off, dur, ld in ((0.0, 0.7, 94), (1.5, 0.6, 82), (2.5, 0.7, 88), (3.5, 0.45, 76)):
                l0.chord(b + off, dur, NYLON, [n(x) for x in ch[:3]], ld, spread=0.04)

        # Layer 1 (Roll): dotted-quarter bossa sub-bass (walks smoothly in C!) + Rhodes
        if is_breath:
            l1.add(b, 3.6, SUB_BASS, n(bass), 152)
            l1.chord(b, 3.7, RHODES, [n(x) for x in ch], 66, spread=0.08)
        else:
            l1.add(b, 1.35, SUB_BASS, n(bass), 162)
            l1.add(b + 1.5, 0.45, SUB_BASS, n(bass) + 7, 126)
            l1.add(b + 2.0, 1.35, SUB_BASS, n(bass) + 7, 146)
            l1.add(b + 3.5, 0.45, SUB_BASS, n(bass), 122)
            l1.chord(b, 3.6, RHODES, [n(x) for x in ch], 74 if not is_b else 80, spread=0.06)

        # Layer 2 (Cruise): authentic 3-2 bossa clave + soft kick + shaker (drops in intro/breath)
        if not is_intro and not is_breath:
            l2.add(b, 0.35, KICK, 48, 140)
            l2.add(b + 1.5, 0.25, KICK, 48, 106)
            l2.add(b + 2.0, 0.35, KICK, 48, 132)
            l2.add(b + 3.5, 0.25, KICK, 48, 104)
            if i % 2 == 0:
                for c_off in (0.0, 1.5, 3.0):
                    l2.add(b + c_off, 0.18, RIM_CLAVE, 76, 116)
            else:
                for c_off in (1.0, 2.5):
                    l2.add(b + c_off, 0.18, RIM_CLAVE, 76, 116)
            for e in range(8):
                l2.add(b + e * 0.5, 0.14, HAT, 68, 54 if e % 2 == 0 else 36)
        elif is_breath:
            # Bare wooden clave whisper in the harbour mist
            l2.add(b + (0.0 if i % 2 == 0 else 2.5), 0.16, RIM_CLAVE, 76, 78)

        # Layer 4 (Overdrive): glowing choir sky + glass bell water reflections
        if not is_intro and not is_breath:
            l4.add(b, 3.7, CHOIR_OSC, n(ch[-1]) + 12, 64)
            l4.add(b + 1.5, 0.8, GLASS_BELL, n(ch[1]) + 12, 56)
            if i % 2 == 1:
                l4.add(b + 3.0, 0.7, GLASS_BELL, n(ch[0]) + 12, 48)

    def add_A_mel(bar0, lifted=False):
        b0 = bar0 * 4
        mel = [
            (0.0, 1.5, "D5", 122), (1.5, 1.0, "E5", 118), (2.5, 1.5, "B4", 116),
            (4.5, 1.0, "D5", 120), (5.5, 1.5, "G5", 128), (7.0, 1.0, "E5", 118),
            (8.0, 1.5, "E5", 124), (9.5, 1.0, "C5", 116), (10.5, 1.5, "A4", 114),
            (12.0, 2.5, "C5", 122), (14.5, 1.5, "A4", 114),
            (16.0, 1.5, "F#5", 126), (17.5, 1.0, "D5", 118), (18.5, 1.5, "B4", 114),
            (20.0, 2.0, "E5", 126), (22.0, 1.5, "D5", 118),
            (24.0, 1.5, "C5", 122), (25.5, 1.0, "E5", 122), (26.5, 1.5, "G5", 128),
            (28.0, 3.0, "F#5", 128),
        ]
        inst = SYNTH_LEAD if lifted else RHODES
        for off, dur, p, ld in mel:
            l3.add(b0 + off, dur, inst, n(p) + (12 if inst == RHODES else 0), ld, flags=NOTE_OCTAVE_OD)
            if lifted:
                l3.add(b0 + off, dur, RHODES, n(p) + 12, ld * 60 // 100)

    def add_B_mel(bar0, climax=False):
        b0 = bar0 * 4
        mel = [
            (0.0, 1.5, "E5", 128), (1.5, 1.0, "G5", 126), (2.5, 1.5, "A5", 132),
            (4.0, 1.5, "G5", 126), (5.5, 1.0, "Eb5", 124), (6.5, 1.5, "G5", 126),
            (8.0, 1.5, "F#5", 128), (9.5, 1.0, "D5", 120), (10.5, 1.5, "A5", 132),
            (12.0, 2.0, "G#5", 130), (14.0, 1.5, "E5", 122),
            (16.0, 1.5, "G5", 128), (17.5, 1.0, "E5", 122), (18.5, 1.5, "C5", 118),
            (20.0, 2.0, "A5", 132), (22.0, 1.5, "F#5", 126),
            (24.0, 2.5, "G5", 134), (26.5, 1.5, "E5", 122),
            (28.0, 3.0, "D5", 124),
        ]
        for off, dur, p, ld in mel:
            l3.add(b0 + off, dur, SYNTH_LEAD, n(p), ld, flags=NOTE_OCTAVE_OD)
            if climax:
                l3.add(b0 + off, dur, RHODES, n(p) + 12, 82)

    add_A_mel(4, lifted=False)
    add_A_mel(12, lifted=True)
    add_B_mel(20, climax=False)
    add_A_mel(28, lifted=False)

    # Section C (bars 36..43): THE BREATH — warm Brass Lead flugelhorn solo (appears ONLY here!)
    c_flugel = [
        (0.0, 2.5, "B4"), (2.5, 1.5, "D5"),
        (4.0, 2.5, "A4"), (6.5, 1.5, "D5"),
        (8.0, 2.5, "G4"), (10.5, 1.5, "B4"),
        (12.0, 3.2, "A4"),
        (16.0, 2.0, "E5"), (18.0, 2.0, "C5"),
        (20.0, 2.5, "D5"), (22.5, 1.5, "B4"),
        (24.0, 2.0, "C5"), (26.0, 2.0, "E5"),
        (28.0, 3.2, "F#5"),
    ]
    for off, dur, p in c_flugel:
        l3.add(36 * 4 + off, dur, BRASS_LEAD, n(p), 116)

    add_B_mel(44, climax=True)
    for off, dur, p in ((0.0, 2.0, "E5"), (2.0, 2.0, "G5"), (4.0, 2.0, "E5"),
                        (6.0, 2.0, "C5"), (8.0, 2.5, "F#5"), (12.0, 3.2, "G5")):
        l3.add(52 * 4 + off, dur, SYNTH_LEAD, n(p), 124)

    return Piece(3, [l0, l1, l2, l3, l4], on=1, fade=420, lead=0, bpm=120)


def all_first_cassettes():
    return [coast_waltz(), corniche_synthwave(), port_bossa()]
