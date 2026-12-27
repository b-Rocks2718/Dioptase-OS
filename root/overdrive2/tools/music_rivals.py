"""Seven bespoke 3-stage rival duel pieces (15..21) for OVERDRIVE 2:
  15. MUSIC_RIVAL_ODETTE — White Cabriolet: poised French synth-noir sprint (F#m, 32 bars)
  16. MUSIC_RIVAL_BRAM   — Sergeant Bram: city chase built on the two-tone siren fourth (Cm, 32 bars)
  17. MUSIC_RIVAL_INES   — Ines and the Haul: heavy, slow, unstoppable 5/4 stomp (Dm, 24 bars of 5/4)
  18. MUSIC_RIVAL_TWINS  — Pim and Po: two voices finishing each other's lines (Em, 32 bars)
  19. MUSIC_RIVAL_VEIT   — Veit: cheerful alpine postman's tune that gets faster across stages (A major, 32 bars)
  20. MUSIC_RIVAL_SAL    — Sal: almost without rhythm, dark shimmering water (Gm, 24 bars)
  21. MUSIC_RIVAL_SEVEN  — The Other Seven: our Coast cassette played as it was then (Am->A major, 3/4, 32 bars)

Every rival uses bits 0..2 (LAYER_STAGE_1..3) to tell a three-stage duel story
plus bit 4 (LAYER_OVERDRIVE) for overdrive shimmer, with zero cross-layer
minor-second clashes.
"""
from music_theme import (
    Piece, Track, n,
    ANALOG_BASS, SUB_BASS, WARM_PAD, RHODES, NYLON, SYNTH_LEAD,
    ARP_PLUCK, BRASS_LEAD, CHOIR_OSC, GLASS_BELL,
    KICK, SNARE, HAT, RIM_CLAVE, ACID_BASS, ORGAN_SURF, NOTE_OCTAVE_OD,
)


def rival_odette():
    """Rival 1: Odette — poised, swift, daring French synth-noir on the coast hairpins.
    32 bars x 4 beats = 128 beats (64 s), F# minor, 120 BPM."""
    beats = 128
    A = [
        ("F#2", ["F#3", "A3", "C#4"], ["F#4", "A4", "C#5", "E5"]),
        ("D2",  ["F#3", "A3", "D4"],  ["F#4", "A4", "D5", "F#5"]),
        ("B1",  ["F#3", "B3", "D4"],  ["F#4", "B4", "D5", "F#5"]),
        ("C#2", ["G#3", "C#4", "F4"], ["G#4", "C#5", "F5", "G#5"]),
        ("F#2", ["F#3", "A3", "C#4"], ["F#4", "A4", "C#5", "F#5"]),
        ("E2",  ["G#3", "B3", "E4"],  ["G#4", "B4", "E5", "G#5"]),
        ("D2",  ["F#3", "A3", "D4"],  ["F#4", "A4", "D5", "A4"]),
        ("C#2", ["G#3", "C#4", "F4"], ["G#4", "C#5", "F5", "C#5"]),
    ]
    B = [
        ("B1",  ["F#3", "B3", "D4"],  ["B4", "D5", "F#5", "D5"]),
        ("C#2", ["G#3", "C#4", "E4"], ["C#5", "E5", "G#5", "E5"]),
        ("D2",  ["F#3", "A3", "D4"],  ["D5", "F#5", "A5", "F#5"]),
        ("E2",  ["G#3", "B3", "E4"],  ["E5", "G#5", "B5", "G#5"]),
        ("D2",  ["F#3", "A3", "D4"],  ["D5", "F#5", "A5", "F#5"]),
        ("B1",  ["F#3", "B3", "D4"],  ["B4", "D5", "F#5", "D5"]),
        ("C#2", ["G#3", "C#4", "F4"], ["C#5", "F5", "G#5", "F5"]),
        ("C#2", ["G#3", "C#4", "F4"], ["G#4", "C#5", "F5", "G#5"]),
    ]
    bars = A + B + A + B  # 32 bars: A - B - A' - B'

    s1, s2, s3, sp, od = [Track(beats) for _ in range(5)]

    for i, (bass, ch, arp) in enumerate(bars):
        b = i * 4
        # Stage 1: sleek stalking acid bass + crisp pulse + cool offbeat Rhodes stabs
        for e in range(8):
            octv = 12 if e in (2, 6, 7) else 0
            s1.add(b + e * 0.5, 0.36, ACID_BASS, n(bass) + octv, 158 if e % 2 == 0 else 132)
        for q in range(4):
            s1.add(b + q, 0.38, KICK, 46, 170)
        for s in range(8):
            s1.add(b + s * 0.5, 0.12, HAT, 74 if s % 2 == 1 else 68, 72 if s % 2 == 1 else 46)
        s1.chord(b + 1.5, 0.45, RHODES, [n(x) + 12 for x in ch], 80)
        s1.chord(b + 3.5, 0.35, RHODES, [n(x) + 12 for x in ch], 72)

        # Stage 2: full punchy snare + tense sweeping string pad
        s2.add(b + 1.0, 0.38, SNARE, 60, 152)
        s2.add(b + 3.0, 0.38, SNARE, 60, 156)
        if i % 4 == 3:
            s2.add(b + 3.5, 0.3, SNARE, 60, 128)
        s2.chord(b, 3.8, WARM_PAD, [n(x) + 12 for x in ch], 74)

        # Stage 3: urgent racing arps + dramatic brass duel counter-line
        for k in range(8):
            s3.add(b + k * 0.5, 0.28, ARP_PLUCK, n(arp[k % 4]), 82 if k % 2 == 0 else 64)
        if i % 2 == 0:
            s3.add(b, 1.7, BRASS_LEAD, n(ch[2]) + 12, 92)
            s3.add(b + 2.0, 1.7, BRASS_LEAD, n(ch[0]) + 24, 86)

        # Overdrive shimmer
        for k in range(4):
            od.add(b + k, 0.6, GLASS_BELL, n(arp[k % 4]) + 12, 68)

    # Odette's poised, swift melody across A - B - A' - B'
    mel_ab = [
        (0.0, 1.0, "C#6", 136), (1.0, 0.5, "B5", 124), (1.5, 0.5, "A5", 124), (2.0, 1.5, "F#5", 134),
        (4.0, 1.5, "A5", 132), (5.5, 0.5, "F#5", 124), (6.0, 1.5, "D5", 128),
        (8.0, 1.0, "B5", 134), (9.0, 1.0, "A5", 126), (10.0, 1.5, "F#5", 132),
        (12.0, 3.0, "G#5", 136),
        (16.0, 1.0, "C#6", 138), (17.0, 0.5, "E6", 134), (17.5, 0.5, "C#6", 126), (18.0, 1.5, "A5", 132),
        (20.0, 1.5, "B5", 134), (21.5, 0.5, "G#5", 126), (22.0, 1.5, "E5", 128),
        (24.0, 1.5, "F#5", 132), (25.5, 0.5, "A5", 128), (26.0, 1.5, "D6", 138),
        (28.0, 3.0, "C#6", 138),
        (32.0, 1.5, "D6", 140), (33.5, 0.5, "B5", 130), (34.0, 2.0, "F#5", 134),
        (36.0, 1.5, "E6", 142), (37.5, 0.5, "C#6", 132), (38.0, 2.0, "G#5", 134),
        (40.0, 1.5, "F#6", 144), (41.5, 0.5, "D6", 134), (42.0, 2.0, "A5", 136),
        (44.0, 3.0, "G#5", 138),
        (48.0, 1.5, "A5", 136), (49.5, 0.5, "F#5", 128), (50.0, 2.0, "D5", 132),
        (52.0, 1.5, "B5", 136), (53.5, 0.5, "F#5", 128), (54.0, 2.0, "D5", 132),
        (56.0, 2.0, "G#5", 136), (58.0, 2.0, "C#6", 140),
        (60.0, 3.2, "C#6", 136),
    ]
    for rep in (0, 64):
        for bt, dur, pitch, ld in mel_ab:
            s2.add(rep + bt, dur, SYNTH_LEAD, n(pitch), ld, flags=NOTE_OCTAVE_OD)
            if rep == 64 and bt in (0.0, 16.0, 32.0, 40.0):
                s2.add(rep + bt, dur, GLASS_BELL, n(pitch), 86)

    return Piece(15, [s1, s2, s3, sp, od], on=1, fade=300, lead=0, bpm=120)


def rival_bram():
    """Rival 2: Sergeant Bram — city chase built around the two-tone police siren fourth.
    32 bars x 4 beats = 128 beats (64 s), C minor, 120 BPM.
    Every chord carries a consonant perfect-fourth siren interval (G-C, Eb-Ab, D-G, C-F)."""
    beats = 128
    # (bass, triad, siren_low, siren_high) — siren pair is strictly consonant with the chord!
    A = [
        ("C2",  ["C3", "Eb3", "G3"],  "G4", "C5"),
        ("C2",  ["C3", "Eb3", "G3"],  "G4", "C5"),
        ("Ab1", ["C3", "Eb3", "Ab3"], "Eb4", "Ab4"),
        ("G2",  ["B2", "D3", "G3"],   "D4", "G4"),
        ("C2",  ["C3", "Eb3", "G3"],  "G4", "C5"),
        ("F2",  ["C3", "F3", "Ab3"],  "C4", "F4"),
        ("Ab1", ["C3", "Eb3", "Ab3"], "Eb4", "Ab4"),
        ("G2",  ["B2", "D3", "G3"],   "D4", "G4"),
    ]
    B = [
        ("F2",  ["C3", "F3", "Ab3"],  "C4", "F4"),
        ("G2",  ["B2", "D3", "G3"],   "D4", "G4"),
        ("C2",  ["C3", "Eb3", "G3"],  "G4", "C5"),
        ("Eb2", ["Bb2", "Eb3", "G3"], "Bb4", "Eb5"),
        ("Ab1", ["C3", "Eb3", "Ab3"], "Eb4", "Ab4"),
        ("F2",  ["C3", "F3", "Ab3"],  "C4", "F4"),
        ("G2",  ["B2", "D3", "G3"],   "D4", "G4"),
        ("G2",  ["B2", "D3", "G3"],   "D4", "G4"),
    ]
    bars = A + B + A + B

    s1, s2, s3, sp, od = [Track(beats) for _ in range(5)]

    for i, (bass, ch, slo, shi) in enumerate(bars):
        b = i * 4
        # Stage 1: heavy stalking chase bass + kick/hat + unmistakable two-tone siren fourth!
        for e in range(8):
            s1.add(b + e * 0.5, 0.36, ACID_BASS, n(bass) + (12 if e in (3, 7) else 0),
                   162 if e % 2 == 0 else 132)
        for q in range(4):
            s1.add(b + q, 0.38, KICK, 44, 176)
        for e in range(8):
            s1.add(b + e * 0.5, 0.12, HAT, 74 if e % 2 == 1 else 66, 70 if e % 2 == 1 else 44)
        # Signature two-tone police siren motif alternating hi-lo on the half-bar!
        s1.add(b, 1.85, ORGAN_SURF, n(shi), 82)
        s1.add(b + 2.0, 1.85, ORGAN_SURF, n(slo), 78)

        # Stage 2: urgent chase snare + dark pad + Bram's brass siren-interval lead!
        s2.add(b + 1.0, 0.38, SNARE, 60, 156)
        s2.add(b + 3.0, 0.38, SNARE, 60, 160)
        if i % 2 == 1:
            s2.add(b + 3.5, 0.3, SNARE, 58, 128)
        s2.chord(b, 3.8, WARM_PAD, [n(x) + 12 for x in ch], 74)
        # Brass pursuit hook built on the hi-lo siren fourth!
        s2.add(b, 1.0, BRASS_LEAD, n(shi) + 12, 136, flags=NOTE_OCTAVE_OD)
        s2.add(b + 1.0, 0.5, BRASS_LEAD, n(slo) + 12, 124)
        s2.add(b + 1.5, 0.5, BRASS_LEAD, n(shi) + 12, 130)
        s2.add(b + 2.0, 1.7, BRASS_LEAD, n(slo) + 12, 132)

        # Stage 3: flashing red-and-blue double-time siren arp + frantic double snare!
        for k in range(8):
            p_siren = n(shi) + 12 if k % 2 == 0 else n(slo) + 12
            s3.add(b + k * 0.5, 0.32, ARP_PLUCK, p_siren, 88 if k % 2 == 0 else 72)
        s3.add(b + 2.5, 0.28, SNARE, 62, 122)
        s3.add(b, 3.6, CHOIR_OSC, n(shi) + 12, 74)

        # Overdrive
        for k in range(4):
            od.add(b + k, 0.55, GLASS_BELL, n(shi if k % 2 == 0 else slo) + 12, 68)

    return Piece(16, [s1, s2, s3, sp, od], on=1, fade=280, lead=0, bpm=120)


def rival_ines():
    """Rival 3: Ines and the Haul — heavy, slow, unstoppable in true 5/4 meter!
    24 bars x 5 beats = 120 beats (60 s), D minor, 120 BPM (grouped 3 + 2)."""
    beats = 120
    # 5/4 chord progression (24 bars: A(8) + B(8) + A'(8))
    A = [
        ("D2",  ["D3", "F3", "A3"]),
        ("D2",  ["D3", "F3", "A3"]),
        ("C2",  ["C3", "E3", "G3"]),
        ("Bb1", ["D3", "F3", "Bb3"]),
        ("D2",  ["D3", "F3", "A3"]),
        ("G2",  ["D3", "G3", "Bb3"]),
        ("Bb1", ["D3", "F3", "Bb3"]),
        ("A1",  ["E3", "A3", "C#4"]),
    ]
    B = [
        ("Bb1", ["D3", "F3", "Bb3"]),
        ("C2",  ["C3", "E3", "G3"]),
        ("D2",  ["D3", "F3", "A3"]),
        ("D2",  ["D3", "F3", "A3"]),
        ("G2",  ["D3", "G3", "Bb3"]),
        ("F2",  ["C3", "F3", "A3"]),
        ("A1",  ["E3", "A3", "C#4"]),
        ("A1",  ["E3", "A3", "C#4"]),
    ]
    bars = A + B + A  # 24 bars of 5/4!

    s1, s2, s3, sp, od = [Track(beats) for _ in range(5)]

    for i, (bass, ch) in enumerate(bars):
        b = i * 5  # 5 beats per bar!
        # Stage 1: massive unstoppable 5/4 diesel ostinato (3 + 2 grouping: 0, 1.5, 3.0, 4.0)
        s1.add(b, 1.4, SUB_BASS, n(bass), 182)
        s1.add(b + 1.5, 1.35, ANALOG_BASS, n(bass), 166)
        s1.add(b + 3.0, 0.9, SUB_BASS, n(bass) + 7, 174)
        s1.add(b + 4.0, 0.85, ANALOG_BASS, n(bass) + 12, 152)
        # Slow titanic 5/4 stomp: huge kick on 1 & 4, massive snare on 3!
        s1.add(b, 0.5, KICK, 40, 188)
        s1.add(b + 1.5, 0.4, KICK, 40, 154)
        s1.add(b + 3.0, 0.48, SNARE, 54, 168)
        s1.add(b + 4.0, 0.4, KICK, 40, 162)
        for q in range(5):
            s1.add(b + q, 0.14, HAT, 68 if q in (0, 3) else 62, 64 if q in (0, 3) else 44)

        # Stage 2: dark unstoppable organ weight + titanic 5/4 brass theme
        s2.chord(b, 4.8, ORGAN_SURF, [n(x) for x in ch], 80)
        s2.add(b, 2.8, BRASS_LEAD, n(ch[2]) + 12, 134, flags=NOTE_OCTAVE_OD)
        s2.add(b + 3.0, 1.8, BRASS_LEAD, n(ch[0]) + 12, 128)

        # Stage 3: iron-train wheel clanks + towering choir & brass octave!
        for off in (0.0, 1.0, 2.0, 3.0, 4.0, 4.5):
            s3.add(b + off, 0.18, RIM_CLAVE, 70, 118 if off in (0.0, 3.0) else 92)
        s3.chord(b, 4.8, CHOIR_OSC, [n(ch[0]) + 12, n(ch[2]) + 12], 82)
        s3.add(b + 3.0, 1.8, SYNTH_LEAD, n(ch[1]) + 24, 108)

        # Overdrive: deep bell toll on beat 1 and beat 4 of every 5/4 bar
        od.add(b, 1.8, GLASS_BELL, n(ch[2]) + 12, 72)
        od.add(b + 3.0, 1.6, GLASS_BELL, n(ch[0]) + 24, 68)

    return Piece(17, [s1, s2, s3, sp, od], on=1, fade=340, lead=0, bpm=120)


def rival_twins():
    """Rival 4: Pim and Po — two nimble motorcycle voices finishing each other's lines!
    32 bars x 4 beats = 128 beats (64 s), E minor, 120 BPM.
    Pim = SYNTH_LEAD (mid-high, cheeky); Po = ORGAN_SURF/ARP_PLUCK (higher, bright)."""
    beats = 128
    A = [
        ("E2", ["E3", "G3", "B3"]),
        ("G2", ["G3", "B3", "D4"]),
        ("C2", ["G3", "C4", "E4"]),
        ("D2", ["A3", "D4", "F#4"]),
        ("E2", ["E3", "G3", "B3"]),
        ("A2", ["A3", "C4", "E4"]),
        ("C2", ["G3", "C4", "E4"]),
        ("B1", ["F#3", "B3", "D#4"]),
    ]
    B = [
        ("C2", ["G3", "C4", "E4"]),
        ("D2", ["A3", "D4", "F#4"]),
        ("E2", ["E3", "G3", "B3"]),
        ("G2", ["G3", "B3", "D4"]),
        ("A2", ["A3", "C4", "E4"]),
        ("C2", ["G3", "C4", "E4"]),
        ("B1", ["F#3", "B3", "D#4"]),
        ("B1", ["F#3", "B3", "D#4"]),
    ]
    bars = A + B + A + B

    s1, s2, s3, sp, od = [Track(beats) for _ in range(5)]

    for i, (bass, ch) in enumerate(bars):
        b = i * 4
        # Stage 1: zippy motorcycle bass + racing kick/hat + 2-beat call & response!
        for e in range(8):
            s1.add(b + e * 0.5, 0.34, ACID_BASS, n(bass) + (12 if e % 2 == 1 else 0),
                   156 if e % 2 == 0 else 128)
        for q in range(4):
            s1.add(b + q, 0.34, KICK, 48, 168)
        for e in range(8):
            s1.add(b + e * 0.5, 0.1, HAT, 76 if e % 2 == 1 else 68, 72 if e % 2 == 1 else 46)
        # Pim starts beats 0..2, Po finishes beats 2..4!
        s1.add(b, 0.5, SYNTH_LEAD, n(ch[0]) + 12, 118)
        s1.add(b + 0.5, 0.5, SYNTH_LEAD, n(ch[1]) + 12, 114)
        s1.add(b + 1.0, 0.85, SYNTH_LEAD, n(ch[2]) + 12, 122)
        s1.add(b + 2.0, 0.5, ORGAN_SURF, n(ch[2]) + 24, 116)
        s1.add(b + 2.5, 0.5, ORGAN_SURF, n(ch[1]) + 24, 112)
        s1.add(b + 3.0, 0.85, ORGAN_SURF, n(ch[0]) + 24, 120)

        # Stage 2: brisk snare + faster 1-beat interlocking hocket (Pim 0, Po 1, Pim 2, Po 3)!
        s2.add(b + 1.0, 0.34, SNARE, 64, 152)
        s2.add(b + 3.0, 0.34, SNARE, 64, 154)
        s2.add(b + 0.0, 0.45, SYNTH_LEAD, n(ch[1]) + 24, 128, flags=NOTE_OCTAVE_OD)
        s2.add(b + 0.5, 0.45, SYNTH_LEAD, n(ch[2]) + 24, 122)
        s2.add(b + 1.0, 0.45, ORGAN_SURF, n(ch[0]) + 24, 126)
        s2.add(b + 1.5, 0.45, ORGAN_SURF, n(ch[2]) + 24, 120)
        s2.add(b + 2.0, 0.45, SYNTH_LEAD, n(ch[2]) + 24, 132, flags=NOTE_OCTAVE_OD)
        s2.add(b + 2.5, 0.45, SYNTH_LEAD, n(ch[1]) + 24, 124)
        s2.add(b + 3.0, 0.45, ORGAN_SURF, n(ch[0]) + 36, 128)
        s2.add(b + 3.5, 0.45, ORGAN_SURF, n(ch[2]) + 24, 122)

        # Stage 3: breathless half-beat twin weaving (ARP_PLUCK <-> GLASS_BELL) + double snare!
        for k in range(8):
            inst = ARP_PLUCK if k % 2 == 0 else GLASS_BELL
            octv = 12 if k % 2 == 0 else 24
            s3.add(b + k * 0.5, 0.28, inst, n(ch[k % 3]) + octv, 88)
        s3.add(b + 2.5, 0.26, SNARE, 64, 124)

        # Overdrive
        od.chord(b, 3.6, WARM_PAD, [n(ch[0]) + 12, n(ch[2]) + 12], 70)

    return Piece(18, [s1, s2, s3, sp, od], on=1, fade=260, lead=0, bpm=120)


def rival_veit():
    """Rival 5: Veit — a cheerful alpine postman's tune that gets faster across stages!
    32 bars x 4 beats = 128 beats (64 s), A major, 120 BPM.
    Stage 1: jaunty half-time oom-pah march; Stage 2: brisk 8th-note rally gallop;
    Stage 3: breathless double-time mountain sprint!"""
    beats = 128
    A = [
        ("A2",  ["A3", "C#4", "E4"]),
        ("E2",  ["G#3", "B3", "E4"]),
        ("F#2", ["A3", "C#4", "F#4"]),
        ("D2",  ["A3", "D4", "F#4"]),
        ("A2",  ["A3", "C#4", "E4"]),
        ("D2",  ["A3", "D4", "F#4"]),
        ("E2",  ["G#3", "B3", "E4"]),
        ("A2",  ["A3", "C#4", "E4"]),
    ]
    B = [
        ("D2",  ["A3", "D4", "F#4"]),
        ("E2",  ["G#3", "B3", "E4"]),
        ("C#2", ["G#3", "C#4", "E4"]),
        ("F#2", ["A3", "C#4", "F#4"]),
        ("B1",  ["B3", "D4", "F#4"]),
        ("E2",  ["G#3", "B3", "E4"]),
        ("D2",  ["A3", "D4", "F#4"]),
        ("E2",  ["G#3", "B3", "E4"]),
    ]
    bars = A + B + A + B

    s1, s2, s3, sp, od = [Track(beats) for _ in range(5)]

    # Cheerful whistleable alpine post-horn melody (A - B)
    tune_a = [
        (0.0, 1.0, "E5"), (1.0, 1.0, "A5"), (2.0, 1.0, "C#6"), (3.0, 1.0, "A5"),
        (4.0, 1.5, "B5"), (5.5, 0.5, "G#5"), (6.0, 2.0, "E5"),
        (8.0, 1.0, "F#5"), (9.0, 1.0, "A5"), (10.0, 2.0, "C#6"),
        (12.0, 2.0, "D6"), (14.0, 2.0, "A5"),
        (16.0, 1.0, "E5"), (17.0, 1.0, "A5"), (18.0, 1.0, "C#6"), (19.0, 1.0, "E6"),
        (20.0, 2.0, "D6"), (22.0, 2.0, "F#5"),
        (24.0, 1.5, "G#5"), (25.5, 0.5, "B5"), (26.0, 2.0, "E5"),
        (28.0, 3.0, "A5"),
    ]
    tune_b = [
        (0.0, 1.0, "F#5"), (1.0, 1.0, "A5"), (2.0, 2.0, "D6"),
        (4.0, 1.0, "G#5"), (5.0, 1.0, "B5"), (6.0, 2.0, "E6"),
        (8.0, 1.5, "E6"), (9.5, 0.5, "C#6"), (10.0, 2.0, "G#5"),
        (12.0, 2.0, "A5"), (14.0, 2.0, "F#5"),
        (16.0, 1.0, "F#5"), (17.0, 1.0, "D5"), (18.0, 2.0, "B5"),
        (20.0, 1.5, "G#5"), (21.5, 0.5, "B5"), (22.0, 2.0, "E5"),
        (24.0, 2.0, "D6"), (26.0, 2.0, "A5"),
        (28.0, 3.0, "B5"),
    ]

    for i, (bass, ch) in enumerate(bars):
        b = i * 4
        # Stage 1: jaunty unhurried alpine oom-pah march (kick 1 & 3, acoustic nylon 2 & 4!)
        s1.add(b, 1.8, SUB_BASS, n(bass), 162)
        s1.add(b + 2.0, 1.8, SUB_BASS, n(bass) + 7, 146)
        s1.add(b, 0.4, KICK, 48, 160)
        s1.add(b + 2.0, 0.4, KICK, 48, 152)
        s1.chord(b + 1.0, 0.65, NYLON, [n(x) for x in ch], 92)
        s1.chord(b + 3.0, 0.65, NYLON, [n(x) for x in ch], 92)
        s1.add(b + 1.0, 0.18, RIM_CLAVE, 78, 102)
        s1.add(b + 3.0, 0.18, RIM_CLAVE, 78, 102)

        # Stage 2: TWICE AS BRISK! Snare joins, bass switches to galloping 8ths!
        for e in range(8):
            s2.add(b + e * 0.5, 0.36, ANALOG_BASS, n(bass) + (12 if e % 2 == 1 else 0),
                   144 if e % 2 == 0 else 118)
        s2.add(b + 1.0, 0.34, SNARE, 62, 146)
        s2.add(b + 3.0, 0.34, SNARE, 62, 150)
        for e in range(8):
            s2.add(b + e * 0.5, 0.12, HAT, 74 if e % 2 == 1 else 68, 66 if e % 2 == 1 else 44)

        # Stage 3: DOUBLE-TIME BREATHLESS SPRINT! Offbeat snare & 16th-feel snow arps!
        for q in range(4):
            s3.add(b + q + 0.5, 0.24, SNARE, 64, 120)
            s3.add(b + q, 0.28, KICK, 48, 156)
        for k in range(8):
            s3.add(b + k * 0.5, 0.28, ARP_PLUCK, n(ch[k % 3]) + 12, 82)
            s3.add(b + k * 0.5 + 0.25, 0.2, GLASS_BELL, n(ch[(k + 1) % 3]) + 24, 58)

        # Overdrive
        od.add(b, 3.6, CHOIR_OSC, n(ch[2]) + 12, 72)

    # Place Veit's cheerful post-horn tune on Stage 1 (broad Brass) and doubled briskly on Stage 2 (Synth)!
    for rep in (0, 64):
        for off, dur, p in tune_a:
            s1.add(rep + off, dur, BRASS_LEAD, n(p), 124)
            # Stage 2 adds nimble 8th-note cheerful bounce on top!
            s2.add(rep + off, min(dur, 0.5), SYNTH_LEAD, n(p), 128, flags=NOTE_OCTAVE_OD)
            if dur >= 1.5:
                s2.add(rep + off + 0.5, 0.45, SYNTH_LEAD, n(p), 108)
        for off, dur, p in tune_b:
            s1.add(rep + 32 + off, dur, BRASS_LEAD, n(p), 126)
            s2.add(rep + 32 + off, min(dur, 0.5), SYNTH_LEAD, n(p), 130, flags=NOTE_OCTAVE_OD)
            if dur >= 1.5:
                s2.add(rep + 32 + off + 0.5, 0.45, SYNTH_LEAD, n(p), 110)

    return Piece(19, [s1, s2, s3, sp, od], on=1, fade=280, lead=0, bpm=120)


def rival_sal():
    """Rival 6: Sal — almost without rhythm, water!
    24 bars x 4 beats = 96 beats (48 s), G minor / D Dorian, 120 BPM.
    No march or backbeat: floating choir, slow tidal sub-bass, irregular water drops."""
    beats = 96
    A = [
        ("G2",  ["G3", "Bb3", "D4"]),
        ("Eb2", ["G3", "Bb3", "Eb4"]),
        ("F2",  ["A3", "C4", "F4"]),
        ("D2",  ["A3", "D4", "F4"]),
        ("G2",  ["G3", "Bb3", "D4"]),
        ("C2",  ["G3", "C4", "Eb4"]),
        ("Eb2", ["G3", "Bb3", "Eb4"]),
        ("D2",  ["A3", "D4", "F#4"]),
    ]
    B = [
        ("C2",  ["G3", "C4", "Eb4"]),
        ("G2",  ["G3", "Bb3", "D4"]),
        ("Eb2", ["G3", "Bb3", "Eb4"]),
        ("F2",  ["A3", "C4", "F4"]),
        ("D2",  ["A3", "D4", "F4"]),
        ("Eb2", ["G3", "Bb3", "Eb4"]),
        ("C2",  ["G3", "C4", "Eb4"]),
        ("D2",  ["A3", "D4", "F#4"]),
    ]
    bars = A + B + A

    s1, s2, s3, sp, od = [Track(beats) for _ in range(5)]

    for i, (bass, ch) in enumerate(bars):
        b = i * 4
        # Stage 1: NO DRUMS — slow deep tidal sub-bass + hollow choir + off-grid water drops!
        s1.add(b, 3.85, SUB_BASS, n(bass), 160)
        s1.chord(b, 3.9, CHOIR_OSC, [n(x) for x in ch], 78)
        # Irregular floating bell ripples (no steady pulse)
        off1 = (i * 0.75) % 2.0
        off2 = 2.0 + ((i * 0.5 + 0.75) % 1.25)
        s1.add(b + off1, min(1.5, 3.85 - off1), GLASS_BELL, n(ch[2]) + 12, 74)
        s1.add(b + off2, min(1.1, 3.85 - off2), GLASS_BELL, n(ch[1]) + 12, 62)

        # Stage 2: liquid drifting Rhodes & Nylon melody — still unmeasured water, just sparse rim echo
        s2.chord(b + 0.5, 3.2, RHODES, [n(x) + 12 for x in ch], 74, spread=0.18)
        s2.add(b + 0.25, 2.2, NYLON, n(ch[2]) + 12, 108)
        s2.add(b + 2.75, 1.1, NYLON, n(ch[0]) + 12, 92)
        if i % 2 == 1:
            s2.add(b + 2.5, 0.2, RIM_CLAVE, 68, 72)

        # Stage 3: rising tide — swirling harp-like ARP_PLUCK waves + soaring submerged lead
        for k, off in enumerate((0.0, 0.75, 1.5, 2.25, 3.0)):
            s3.add(b + off, 0.65, ARP_PLUCK, n(ch[k % 3]) + 12, 74)
        s3.add(b, 3.6, SYNTH_LEAD, n(ch[2]) + 12, 108, flags=NOTE_OCTAVE_OD)
        # Only a single slow deep water-pressure thump every 2 bars!
        if i % 2 == 0:
            s3.add(b, 0.6, KICK, 38, 136)

        # Overdrive: shimmering sea surface above
        od.chord(b, 3.8, WARM_PAD, [n(ch[1]) + 12, n(ch[2]) + 12], 70)

    return Piece(20, [s1, s2, s3, sp, od], on=1, fade=480, lead=0, bpm=120)


def rival_seven():
    """Rival 7: The Other Seven — our car's own Coast cassette, played as it was then!
    32 bars x 3 beats = 96 beats (48 s), 3/4 waltz-sprint, A minor -> radiant A major, 120 BPM.
    Uses the exact Coast waltz melody (E5-A5-G5 | F5--C5 | E5-G5-E5 | D5---),
    re-orchestrated bright, fierce, proud, and young on the Old Ring!"""
    beats = 96
    # Same harmonic skeleton as MUSIC_COAST (bars 0..15), then triumphant golden reprise!
    A_coast = [
        ("A2", ["A3", "C4", "E4"]),
        ("F2", ["A3", "C4", "F4"]),
        ("C3", ["G3", "C4", "E4"]),
        ("G2", ["G3", "B3", "D4"]),
        ("D2", ["A3", "D4", "F4"]),
        ("A2", ["A3", "C4", "E4"]),
        ("F2", ["A3", "C4", "F4"]),
        ("E2", ["G#3", "B3", "E4"]),
    ]
    B_young = [
        ("A2", ["A3", "C4", "E4"]),
        ("G2", ["G3", "B3", "D4"]),
        ("C3", ["G3", "C4", "E4"]),
        ("F2", ["A3", "C4", "F4"]),
        ("D2", ["A3", "D4", "F4"]),
        ("G2", ["G3", "B3", "D4"]),
        ("C3", ["G3", "C4", "E4"]),
        ("E2", ["G#3", "B3", "E4"]),
    ]
    # Final 8 bars blossom into triumphant major-tinted remembrance (Am -> F -> G -> A major!)
    C_gold = [
        ("A2", ["A3", "C#4", "E4"]),
        ("D2", ["A3", "D4", "F#4"]),
        ("E2", ["G#3", "B3", "E4"]),
        ("A2", ["A3", "C#4", "E4"]),
        ("F#2", ["A3", "C#4", "F#4"]),
        ("D2", ["A3", "D4", "F#4"]),
        ("E2", ["G#3", "B3", "E4"]),
        ("A2", ["A3", "C#4", "E4"]),
    ]
    bars = A_coast + B_young + A_coast + C_gold  # 32 bars of 3/4!

    s1, s2, s3, sp, od = [Track(beats) for _ in range(5)]

    for i, (bass, ch) in enumerate(bars):
        b = i * 3
        # Stage 1: driving vintage 3/4 combo — bold walking ANALOG_BASS + bright ORGAN + sprint kit!
        for k in range(6):
            step = 12 if k in (3, 5) else 0
            s1.add(b + k * 0.5, 0.38, ANALOG_BASS, n(bass) + step, 158 if k % 2 == 0 else 130)
        s1.chord(b, 0.8, ORGAN_SURF, [n(x) for x in ch], 82)
        s1.chord(b + 1.5, 0.6, NYLON, [n(x) for x in ch], 88)
        s1.add(b, 0.38, KICK, 46, 174)
        s1.add(b + 1.5, 0.32, KICK, 46, 142)
        s1.add(b + 1.0, 0.34, SNARE, 62, 144)
        s1.add(b + 2.0, 0.34, SNARE, 62, 148)
        for sub in range(6):
            s1.add(b + sub * 0.5, 0.12, HAT, 74 if sub % 2 == 1 else 68, 68 if sub % 2 == 1 else 46)

        # Stage 2: warm vintage string pad supporting the proud Coast theme
        s2.chord(b, 2.85, WARM_PAD, [n(x) + 12 for x in ch], 78)

        # Stage 3: fearless arpeggio race + choir octave lift!
        for k in range(6):
            s3.add(b + k * 0.5, 0.3, ARP_PLUCK, n(ch[k % 3]) + 12, 82)
        s3.add(b, 2.8, CHOIR_OSC, n(ch[2]) + 12, 80)

        # Overdrive: golden shimmer bells
        for k in range(3):
            od.add(b + k, 0.65, GLASS_BELL, n(ch[k % 3]) + 12, 68)

    # The EXACT Coast melody, played proud, bright, and young on BRASS_LEAD + SYNTH_LEAD!
    coast_a = [
        (0.0, 1.5, "E5"), (1.5, 0.5, "A5"), (2.0, 1.0, "G5"),
        (3.0, 2.0, "F5"), (5.0, 1.0, "C5"),
        (6.0, 1.5, "E5"), (7.5, 0.5, "G5"), (8.0, 1.0, "E5"),
        (9.0, 2.5, "D5"),
        (12.0, 1.5, "F5"), (13.5, 0.5, "D5"), (14.0, 1.0, "A5"),
        (15.0, 2.0, "C5"), (17.0, 1.0, "E5"),
        (18.0, 2.0, "A5"), (20.0, 1.0, "F5"),
        (21.0, 2.6, "E5"),
    ]
    coast_b = [
        (0.0, 1.5, "A5"), (1.5, 0.5, "C6"), (2.0, 1.0, "A5"),
        (3.0, 2.0, "G5"), (5.0, 1.0, "D5"),
        (6.0, 1.5, "E5"), (7.5, 0.5, "G5"), (8.0, 1.0, "C6"),
        (9.0, 2.5, "A5"),
        (12.0, 1.5, "F5"), (13.5, 0.5, "A5"), (14.0, 1.0, "F5"),
        (15.0, 1.5, "G5"), (16.5, 0.5, "F5"), (17.0, 1.0, "D5"),
        (18.0, 2.0, "E5"), (20.0, 1.0, "C5"),
        (21.0, 2.6, "B4"),
    ]
    # Final 8 bars: the same Coast melody transformed into radiant A major!
    coast_gold = [
        (0.0, 1.5, "E5"), (1.5, 0.5, "A5"), (2.0, 1.0, "C#6"),
        (3.0, 2.0, "D6"), (5.0, 1.0, "A5"),
        (6.0, 1.5, "B5"), (7.5, 0.5, "G#5"), (8.0, 1.0, "E5"),
        (9.0, 2.5, "A5"),
        (12.0, 1.5, "F#5"), (13.5, 0.5, "A5"), (14.0, 1.0, "C#6"),
        (15.0, 2.0, "D6"), (17.0, 1.0, "F#5"),
        (18.0, 2.0, "G#5"), (20.0, 1.0, "B5"),
        (21.0, 2.7, "A5"),
    ]

    for off, dur, p in coast_a:
        s2.add(off, dur, BRASS_LEAD, n(p), 132, flags=NOTE_OCTAVE_OD)
        s2.add(off, dur, SYNTH_LEAD, n(p), 104)
        s2.add(48 + off, dur, SYNTH_LEAD, n(p), 136, flags=NOTE_OCTAVE_OD)
        s2.add(48 + off, dur, BRASS_LEAD, n(p), 112)
    for off, dur, p in coast_b:
        s2.add(24 + off, dur, SYNTH_LEAD, n(p), 134, flags=NOTE_OCTAVE_OD)
        s2.add(24 + off, dur, BRASS_LEAD, n(p) - 12, 92)
    for off, dur, p in coast_gold:
        s2.add(72 + off, dur, BRASS_LEAD, n(p), 140, flags=NOTE_OCTAVE_OD)
        s2.add(72 + off, dur, SYNTH_LEAD, n(p), 118, flags=NOTE_OCTAVE_OD)

    return Piece(21, [s1, s2, s3, sp, od], on=1, fade=300, lead=0, bpm=120)


def all_rivals():
    return [
        rival_odette(),
        rival_bram(),
        rival_ines(),
        rival_twins(),
        rival_veit(),
        rival_sal(),
        rival_seven(),
    ]
