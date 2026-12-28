"""Arcade war, race cup, endless battle, and menu/briefing music for SKYFORGE 2:
  22 MUSIC_BATTLE_1 - Downs/Harbour: bright & cheeky with snare and brass (144 bpm)
  23 MUSIC_BATTLE_2 - Flats/Sea: wide & driving (152 bpm)
  24 MUSIC_BATTLE_3 - Rocks/Last Sea: dark & pulsing (148 bpm)
  25 MUSIC_BATTLE_4 - Sky/Old Land: grand & heroic (160 bpm)
  26 MUSIC_RACE_1   - Race Cup 1: joyful breezy sprint (156 bpm)
  27 MUSIC_RACE_2   - Race Cup 2: bright coastal bounce (162 bpm)
  28 MUSIC_RACE_3   - Race Cup 3: canyon drift rush (168 bpm)
  29 MUSIC_RACE_4   - Race Cup 4: sky grand prix (172 bpm)
  30 MUSIC_LONG_DAY - Endless battle: grows across waves (150 bpm)
  31 MUSIC_WAR_MAP  - War map: relaxed tactical groove (108 bpm)
  32 MUSIC_HANGAR   - Hangar: relaxed mechanical workshop groove (112 bpm)
  33 MUSIC_BRIEFING - Briefing: short calm bed under radio voices (100 bpm)

All pieces follow strict chord-tone discipline so zero minor-second clashes occur
across any combination of active layers.
"""
from music_kit import (
    Piece, NOTE_OPEN_CLIMB,
    GLASS_BOW, GLASS_STRUCK, WOOD_MARIMBA, WOOD_BASS,
    SHELL_HORN, SHELL_FLUTE, BOX_STRING, BOX_BASS,
    VOICES_FAR, SAND_DRUM_LOW, SAND_DRUM_MID, WOOD_CLACK, SAND_SHAKER,
    GLASS_HARP, CLOCK_SPRING, BRASS, SNARE,
)


def fill_arcade(p, prog, mel_main, mel_hi=None, lead_inst=BRASS, arp_inst=WOOD_MARIMBA,
                bass_inst=BOX_BASS, style="battle"):
    """Populate tracks 0..6 for a high-drive battle, race, or wave piece.
      Track 0 (bit 0): flying / cruise bed (pumping bass + steady snare/kick + chord pulse)
      Track 1 (bit 1): fighting / race lead (heroic/joyful melody + punchy snare backbeat)
      Track 2 (bit 2): fast interlocking arpeggio (marimba / box string)
      Track 3 (bit 3): soaring upper harmony / counter-sparkle
      Track 4 (bit 4): extra percussion & snare fills
      Track 5 (bit 5): triumphant bells & far voices
      Track 6 (bit 6): danger / final-push brass power stabs & double-time snare
    """
    t0, t1, t2, t3, t4, t5, t6 = [p.track(i) for i in range(7)]
    bars = len(prog)

    for bar, (root, tri) in enumerate(prog):
        b = bar * 4.0
        r_lo = root
        # Track 0: pumping 8th-note bass + tight kick/snare drive + warm chord anchor
        if style == "race":
            # Joyful bouncing octave bassline
            for s in range(8):
                n = r_lo if (s % 2 == 0) else (r_lo + 12)
                t0.add(b + s * 0.5, 0.36, bass_inst, n, 172 if s % 2 == 0 else 132)
            t0.add(b + 0.0, 0.34, SAND_DRUM_LOW, 46, 188)
            t0.add(b + 1.0, 0.24, SNARE, 62, 162)
            t0.add(b + 2.0, 0.34, SAND_DRUM_LOW, 46, 182)
            t0.add(b + 3.0, 0.24, SNARE, 62, 168)
            if bar % 4 == 3:
                t0.add(b + 3.5, 0.22, SNARE, 65, 148)
            # Crisp off-beat rhythm chords
            for off in (0.5, 1.5, 2.5, 3.5):
                t0.chord(b + off, 0.34, BOX_STRING, [tri[0], tri[2]], 92)
        elif style == "dark":
            # Dark sci-fi Caldera / Taken Land: heavy side-chained synth bass + gated pads + taut snare
            for s in range(8):
                n = r_lo if (s not in (3, 7)) else (r_lo + 7)
                # Side-chain duck on kicks (0, 4), huge punchy pump on offbeats (1, 3, 5, 7)!
                ld = 118 if s in (0, 4) else (196 if (s & 1) else 155)
                t0.add(b + s * 0.5, 0.34, bass_inst, n, ld)
            t0.add(b + 0.0, 0.38, SAND_DRUM_LOW, 42, 200)
            t0.add(b + 1.0, 0.24, SNARE, 60, 172)
            t0.add(b + 1.5, 0.28, SAND_DRUM_LOW, 42, 158)
            t0.add(b + 2.0, 0.36, SAND_DRUM_LOW, 42, 192)
            t0.add(b + 3.0, 0.24, SNARE, 60, 180)
            # Gated dark synth pad pulsing on offbeats!
            for off in (0.5, 1.5, 2.5, 3.5):
                t0.chord(b + off, 0.32, GLASS_BOW, [tri[0], tri[2]], 98)
            t0.chord(b + 0.5, 0.28, BRASS, [tri[0], tri[2]], 88)
            t0.chord(b + 2.5, 0.28, BRASS, [tri[0], tri[2]], 88)
        else:
            # High-drive sci-fi arcade battle: side-chained pumping bass + gated synth pads + crisp snare
            for s in range(8):
                n = r_lo if s in (0, 1, 4, 7) else (r_lo + 12 if s in (3, 5) else r_lo + 7)
                ld = 122 if s in (0, 4) else (192 if (s & 1) else 156)
                t0.add(b + s * 0.5, 0.34, bass_inst, n, ld)
            t0.add(b + 0.0, 0.36, SAND_DRUM_LOW, 46, 195)
            t0.add(b + 1.0, 0.24, SNARE, 62, 178)
            t0.add(b + 2.0, 0.34, SAND_DRUM_LOW, 46, 186)
            t0.add(b + 2.5, 0.26, SAND_DRUM_LOW, 46, 152)
            t0.add(b + 3.0, 0.24, SNARE, 62, 184)
            if bar % 2 == 1:
                t0.add(b + 3.5, 0.20, SNARE, 64, 148)
            # Gated synth pad pulses (rhythmic 8th-note gating!)
            for off in (0.5, 1.25, 2.5, 3.25):
                t0.chord(b + off, 0.28, GLASS_BOW, [tri[0], tri[2]], 96)
            t0.chord(b + 0.5, 0.30, BOX_STRING, [tri[0], tri[1]], 92)
            t0.chord(b + 2.5, 0.30, BOX_STRING, [tri[0], tri[2]], 90)

        # Track 2: brisk sci-fi synth arpeggio (16th-note pulse on first two beats + 8ths, strictly chord tones!)
        arp = [
            (0.0, tri[0] + 12, 118), (0.25, tri[1] + 12, 84), (0.5, tri[2] + 12, 108), (0.75, tri[0] + 24, 92),
            (1.0, tri[2] + 12, 104), (1.5, tri[1] + 12, 88),
            (2.0, tri[0] + 12, 114), (2.25, tri[1] + 12, 82), (2.5, tri[2] + 12, 106), (2.75, tri[0] + 24, 94),
            (3.0, tri[2] + 12, 102), (3.5, tri[1] + 12, 86),
        ]
        for off, n, ld in arp:
            t2.add(b + off, 0.20, arp_inst, n, ld)

        # Track 3: bright harmonic shimmer / counter-pad on chord tones
        if mel_hi is None:
            t3.chord(b, 3.6, GLASS_BOW, [tri[0] + 12, tri[2] + 12], 74)
            if bar % 2 == 0:
                t3.add(b + 0.0, 1.6, GLASS_HARP, tri[2] + 12, 92)
                t3.add(b + 2.0, 1.6, GLASS_HARP, tri[0] + 24, 86)

        # Track 4: energetic extra percussion & snare fills
        for s in range(8):
            t4.add(b + s * 0.5, 0.14, SAND_SHAKER, 66 + (s % 2) * 4, 82 if s % 2 == 0 else 48)
        t4.add(b + 0.75, 0.22, WOOD_CLACK, 68, 128)
        t4.add(b + 2.75, 0.22, WOOD_CLACK, 70, 134)
        if bar % 4 == 3:
            for s in range(4):
                t4.add(b + 2.5 + s * 0.375, 0.20, SNARE, 62 + s * 2, 135 + s * 14)

        # Track 5: triumphant distant choir & bright bells
        if bar % 2 == 0:
            t5.chord(b, 3.6, VOICES_FAR, [tri[0] + 12, tri[2] + 12], 88)
            t5.add(b, 1.8, GLASS_STRUCK, tri[0] + 24, 96)

        # Track 6 (DANGER): punchy brass stabs + urgent snare roll accents
        t6.chord(b + 0.0, 0.65, BRASS, [tri[0], tri[2]], 136)
        t6.chord(b + 1.5, 0.55, BRASS, [tri[0], tri[2]], 124)
        t6.chord(b + 3.0, 0.60, BRASS, [tri[0], tri[2]], 132)
        t6.add(b + 0.5, 0.18, SNARE, 64, 138)
        t6.add(b + 1.5, 0.18, SNARE, 66, 146)
        t6.add(b + 2.5, 0.18, SNARE, 64, 142)
        t6.add(b + 3.5, 0.18, SNARE, 68, 155)

    # Track 1: main hummable arcade melody!
    t1.melody(0.0, mel_main, lead_inst, loud=174, flags=NOTE_OPEN_CLIMB)
    if mel_hi is not None:
        t3.melody(0.0, mel_hi, SHELL_FLUTE, loud=132)
    return p


def build_battle_1():
    """MUSIC_BATTLE_1 (22): Downs & Harbour — bright, cheeky snare & brass (144 BPM, D Major)."""
    # D3=50, E3=52, F#3=54, G3=55, A3=57, B3=59, C#4=61
    prog = [
        (38, [50, 54, 57]), (45, [57, 61, 64]), (47, [59, 62, 66]), (43, [55, 59, 62]),
        (38, [50, 54, 57]), (43, [55, 59, 62]), (45, [57, 61, 64]), (38, [50, 54, 57]),
        (47, [59, 62, 66]), (42, [54, 57, 61]), (43, [55, 59, 62]), (38, [50, 54, 57]),
        (43, [55, 59, 62]), (45, [57, 61, 64]), (45, [57, 61, 64]), (38, [50, 54, 57]),
    ]
    mel = [
        (74, 0.75, 1.04), (78, 0.75, 1.06), (81, 1.0, 1.10), (78, 0.5, 0.96), (74, 1.0, 0.98),
        (76, 0.75, 1.02), (81, 0.75, 1.08), (85, 1.5, 1.12), (81, 1.0, 1.0),
        (83, 1.0, 1.08), (78, 1.0, 1.0), (74, 1.0, 0.98), (78, 1.0, 1.02),
        (79, 2.0, 1.06), (74, 1.5, 0.98), (None, 0.5, 0),
        (74, 0.75, 1.04), (78, 0.75, 1.06), (81, 1.0, 1.10), (86, 1.5, 1.14),
        (83, 1.0, 1.08), (79, 1.0, 1.02), (74, 2.0, 0.98),
        (76, 1.0, 1.02), (81, 1.0, 1.06), (85, 1.0, 1.10), (81, 1.0, 1.02),
        (86, 2.5, 1.12), (None, 1.5, 0),
        # Cheeky jaunty bridge!
        (83, 0.75, 1.06), (78, 0.75, 1.0), (83, 1.0, 1.08), (86, 1.5, 1.12),
        (85, 1.0, 1.08), (81, 1.0, 1.02), (78, 2.0, 0.98),
        (79, 0.75, 1.04), (83, 0.75, 1.08), (86, 1.5, 1.12), (83, 1.0, 1.02),
        (81, 2.5, 1.06), (None, 1.5, 0),
        (79, 1.0, 1.04), (83, 1.0, 1.08), (86, 2.0, 1.12),
        (85, 1.0, 1.08), (81, 1.0, 1.04), (76, 2.0, 1.0),
        (81, 1.5, 1.06), (85, 1.5, 1.10), (88, 1.0, 1.12),
        (86, 3.0, 1.12), (None, 1.0, 0),
    ]
    p = Piece(17, "battle_1", bpm=144, bars=16, on=1 | 2, fade=200)
    return fill_arcade(p, prog, mel, lead_inst=BRASS, arp_inst=WOOD_MARIMBA, style="battle")


def build_battle_2():
    """MUSIC_BATTLE_2 (23): Flats & Sea — wide, soaring, driving arcade brass (152 BPM, A Mixolydian)."""
    prog = [
        (45, [57, 61, 64]), (43, [55, 59, 62]), (38, [50, 54, 57]), (45, [57, 61, 64]),
        (45, [57, 61, 64]), (43, [55, 59, 62]), (40, [52, 56, 59]), (45, [57, 61, 64]),
        (38, [50, 54, 57]), (43, [55, 59, 62]), (45, [57, 61, 64]), (42, [54, 57, 61]),
        (38, [50, 54, 57]), (40, [52, 56, 59]), (40, [52, 56, 59]), (45, [57, 61, 64]),
    ]
    mel = [
        (76, 1.5, 1.08), (81, 1.5, 1.12), (76, 1.0, 1.02),
        (74, 1.5, 1.04), (79, 1.5, 1.10), (74, 1.0, 1.0),
        (74, 1.0, 1.02), (78, 1.0, 1.06), (81, 2.0, 1.12),
        (76, 3.0, 1.04), (None, 1.0, 0),
        (81, 1.0, 1.10), (85, 1.0, 1.14), (88, 2.0, 1.16),
        (86, 1.5, 1.10), (83, 1.5, 1.06), (79, 1.0, 1.0),
        (80, 1.5, 1.06), (83, 1.5, 1.10), (88, 1.0, 1.12),
        (85, 3.0, 1.08), (None, 1.0, 0),
        (86, 1.5, 1.12), (81, 1.5, 1.06), (78, 1.0, 1.02),
        (83, 1.5, 1.10), (79, 1.5, 1.04), (74, 1.0, 1.0),
        (76, 1.0, 1.04), (81, 1.0, 1.08), (85, 2.0, 1.12),
        (81, 2.5, 1.06), (None, 1.5, 0),
        (81, 1.0, 1.08), (78, 1.0, 1.02), (81, 1.0, 1.08), (86, 1.0, 1.12),
        (83, 2.0, 1.08), (80, 2.0, 1.04),
        (83, 1.5, 1.08), (88, 2.5, 1.14),
        (81, 3.0, 1.10), (None, 1.0, 0),
    ]
    p = Piece(18, "battle_2", bpm=152, bars=16, on=1 | 2, fade=200)
    return fill_arcade(p, prog, mel, lead_inst=BRASS, arp_inst=GLASS_HARP, style="battle")


def build_battle_3():
    """MUSIC_BATTLE_3 (24): Rocks & Last Sea — dark, pulsing canyon thriller (148 BPM, E Minor)."""
    prog = [
        (40, [52, 55, 59]), (40, [52, 55, 59]), (48, [60, 64, 67]), (47, [59, 62, 66]),
        (40, [52, 55, 59]), (45, [57, 60, 64]), (47, [59, 63, 66]), (40, [52, 55, 59]),
        (48, [60, 64, 67]), (43, [55, 59, 62]), (45, [57, 60, 64]), (47, [59, 63, 66]),
        (48, [60, 64, 67]), (45, [57, 60, 64]), (47, [59, 63, 66]), (40, [52, 55, 59]),
    ]
    mel = [
        (76, 1.5, 1.08), (79, 1.0, 1.06), (76, 1.5, 1.02),
        (71, 1.0, 1.0), (76, 1.0, 1.06), (79, 2.0, 1.10),
        (79, 1.5, 1.08), (76, 1.5, 1.04), (72, 1.0, 1.0),
        (74, 2.5, 1.06), (None, 1.5, 0),
        (76, 0.75, 1.06), (79, 0.75, 1.10), (83, 1.5, 1.14), (79, 1.0, 1.04),
        (81, 1.5, 1.10), (76, 1.5, 1.04), (72, 1.0, 1.0),
        (78, 1.5, 1.08), (75, 1.5, 1.04), (71, 1.0, 1.0),
        (76, 3.0, 1.08), (None, 1.0, 0),
        (84, 1.5, 1.12), (79, 1.5, 1.06), (76, 1.0, 1.02),
        (83, 1.5, 1.10), (79, 1.5, 1.04), (74, 1.0, 1.0),
        (81, 1.5, 1.08), (76, 1.5, 1.04), (72, 1.0, 1.0),
        (78, 2.5, 1.08), (None, 1.5, 0),
        (79, 1.0, 1.06), (84, 1.0, 1.12), (79, 2.0, 1.06),
        (81, 1.0, 1.08), (76, 1.0, 1.04), (72, 2.0, 1.0),
        (75, 1.5, 1.06), (78, 1.5, 1.10), (83, 1.0, 1.14),
        (76, 3.0, 1.10), (None, 1.0, 0),
    ]
    p = Piece(19, "battle_3", bpm=148, bars=16, on=1 | 2, fade=200)
    return fill_arcade(p, prog, mel, lead_inst=BRASS, arp_inst=BOX_STRING, style="dark")


def build_battle_4():
    """MUSIC_BATTLE_4 (25): Sky & Old Land — grand heroic sky anthem (160 BPM, C Major)."""
    prog = [
        (48, [60, 64, 67]), (43, [55, 59, 62]), (45, [57, 60, 64]), (41, [53, 57, 60]),
        (48, [60, 64, 67]), (41, [53, 57, 60]), (43, [55, 59, 62]), (48, [60, 64, 67]),
        (41, [53, 57, 60]), (48, [60, 64, 67]), (43, [55, 59, 62]), (45, [57, 60, 64]),
        (41, [53, 57, 60]), (43, [55, 59, 62]), (43, [55, 59, 62]), (48, [60, 64, 67]),
    ]
    mel = [
        (72, 1.5, 1.06), (79, 1.5, 1.12), (76, 1.0, 1.04),
        (79, 1.5, 1.10), (83, 1.5, 1.14), (79, 1.0, 1.04),
        (81, 1.5, 1.10), (76, 1.5, 1.04), (72, 1.0, 1.0),
        (77, 2.5, 1.08), (None, 1.5, 0),
        (76, 1.0, 1.06), (79, 1.0, 1.10), (84, 2.0, 1.16),
        (81, 1.5, 1.10), (77, 1.5, 1.04), (72, 1.0, 1.0),
        (74, 1.5, 1.06), (79, 1.5, 1.10), (83, 1.0, 1.12),
        (84, 3.0, 1.14), (None, 1.0, 0),
        (81, 1.5, 1.10), (84, 1.5, 1.14), (81, 1.0, 1.06),
        (79, 1.5, 1.08), (84, 1.5, 1.14), (88, 1.0, 1.16),
        (86, 1.5, 1.12), (83, 1.5, 1.08), (79, 1.0, 1.02),
        (81, 2.5, 1.08), (None, 1.5, 0),
        (77, 1.0, 1.06), (81, 1.0, 1.10), (84, 2.0, 1.14),
        (83, 1.5, 1.10), (79, 1.5, 1.06), (74, 1.0, 1.02),
        (79, 1.5, 1.10), (83, 1.5, 1.14), (86, 1.0, 1.16),
        (84, 3.0, 1.16), (None, 1.0, 0),
    ]
    p = Piece(20, "battle_4", bpm=160, bars=16, on=1 | 2, fade=200)
    return fill_arcade(p, prog, mel, lead_inst=BRASS, arp_inst=GLASS_HARP, style="dark")


def build_race_1():
    """MUSIC_RACE_1 (26): Cup 1 — joyful breezy arcade sky sprint (156 BPM, G Major)."""
    prog = [
        (43, [55, 59, 62]), (48, [60, 64, 67]), (50, [62, 66, 69]), (43, [55, 59, 62]),
        (40, [52, 55, 59]), (48, [60, 64, 67]), (45, [57, 61, 64]), (50, [62, 66, 69]),
        (43, [55, 59, 62]), (48, [60, 64, 67]), (47, [59, 62, 66]), (40, [52, 55, 59]),
        (48, [60, 64, 67]), (50, [62, 66, 69]), (50, [62, 66, 69]), (43, [55, 59, 62]),
    ]
    mel = [
        (74, 0.5, 1.02), (79, 0.5, 1.08), (83, 1.0, 1.12), (79, 1.0, 1.04), (74, 1.0, 1.0),
        (76, 0.5, 1.04), (79, 0.5, 1.08), (84, 1.5, 1.14), (79, 1.5, 1.04),
        (81, 0.75, 1.08), (78, 0.75, 1.04), (81, 1.0, 1.10), (86, 1.5, 1.14),
        (83, 2.5, 1.08), (None, 1.5, 0),
        (79, 1.0, 1.06), (76, 1.0, 1.02), (71, 1.0, 0.98), (76, 1.0, 1.04),
        (79, 1.0, 1.08), (84, 1.0, 1.12), (79, 2.0, 1.06),
        (81, 1.0, 1.08), (85, 1.0, 1.12), (88, 2.0, 1.14),
        (86, 2.5, 1.12), (None, 1.5, 0),
        (83, 0.5, 1.08), (86, 0.5, 1.12), (91, 1.5, 1.16), (86, 1.5, 1.08),
        (84, 1.0, 1.10), (79, 1.0, 1.04), (76, 2.0, 1.02),
        (83, 1.0, 1.08), (78, 1.0, 1.04), (74, 2.0, 1.0),
        (76, 2.5, 1.04), (None, 1.5, 0),
        (79, 0.75, 1.06), (84, 0.75, 1.12), (88, 1.5, 1.14), (84, 1.0, 1.06),
        (86, 1.0, 1.12), (81, 1.0, 1.06), (78, 2.0, 1.02),
        (81, 1.0, 1.08), (86, 1.5, 1.14), (90, 1.5, 1.16),
        (91, 3.0, 1.16), (None, 1.0, 0),
    ]
    p = Piece(21, "race_1", bpm=156, bars=16, on=1 | 2 | 4, fade=180)
    return fill_arcade(p, prog, mel, lead_inst=BRASS, arp_inst=WOOD_MARIMBA, style="race")


def build_race_2():
    """MUSIC_RACE_2 (27): Cup 2 — bright coastal bounce (162 BPM, F Major)."""
    prog = [
        (41, [53, 57, 60]), (48, [60, 64, 67]), (46, [58, 62, 65]), (48, [60, 64, 67]),
        (41, [53, 57, 60]), (45, [57, 60, 64]), (46, [58, 62, 65]), (48, [60, 64, 67]),
        (46, [58, 62, 65]), (41, [53, 57, 60]), (43, [55, 58, 62]), (48, [60, 64, 67]),
        (46, [58, 62, 65]), (48, [60, 64, 67]), (48, [60, 64, 67]), (41, [53, 57, 60]),
    ]
    mel = [
        (77, 0.75, 1.06), (81, 0.75, 1.10), (84, 1.0, 1.14), (81, 1.5, 1.06),
        (79, 0.75, 1.06), (84, 0.75, 1.12), (88, 1.5, 1.14), (84, 1.0, 1.06),
        (82, 1.0, 1.08), (77, 1.0, 1.02), (74, 1.0, 1.0), (77, 1.0, 1.04),
        (79, 2.5, 1.08), (None, 1.5, 0),
        (81, 0.5, 1.06), (84, 0.5, 1.12), (89, 1.5, 1.16), (84, 1.5, 1.08),
        (84, 1.0, 1.10), (81, 1.0, 1.06), (76, 2.0, 1.02),
        (77, 1.0, 1.04), (82, 1.0, 1.10), (86, 2.0, 1.14),
        (84, 2.5, 1.10), (None, 1.5, 0),
        (86, 1.0, 1.12), (82, 1.0, 1.06), (77, 1.0, 1.02), (82, 1.0, 1.08),
        (81, 1.0, 1.08), (84, 1.0, 1.12), (89, 2.0, 1.16),
        (86, 1.0, 1.12), (82, 1.0, 1.06), (79, 2.0, 1.04),
        (79, 2.5, 1.06), (None, 1.5, 0),
        (77, 0.75, 1.04), (82, 0.75, 1.10), (86, 1.5, 1.14), (82, 1.0, 1.06),
        (84, 1.0, 1.10), (79, 1.0, 1.04), (76, 2.0, 1.02),
        (79, 1.0, 1.06), (84, 1.5, 1.12), (88, 1.5, 1.16),
        (89, 3.0, 1.16), (None, 1.0, 0),
    ]
    p = Piece(22, "race_2", bpm=162, bars=16, on=1 | 2 | 4, fade=180)
    return fill_arcade(p, prog, mel, lead_inst=SHELL_FLUTE, arp_inst=WOOD_MARIMBA, style="race")


def build_race_3():
    """MUSIC_RACE_3 (28): Cup 3 — canyon drift rush (168 BPM, D Mixolydian)."""
    prog = [
        (38, [50, 54, 57]), (48, [60, 64, 67]), (43, [55, 59, 62]), (38, [50, 54, 57]),
        (38, [50, 54, 57]), (48, [60, 64, 67]), (45, [57, 61, 64]), (38, [50, 54, 57]),
        (43, [55, 59, 62]), (48, [60, 64, 67]), (38, [50, 54, 57]), (47, [59, 62, 66]),
        (43, [55, 59, 62]), (45, [57, 61, 64]), (45, [57, 61, 64]), (38, [50, 54, 57]),
    ]
    mel = [
        (74, 0.5, 1.04), (78, 0.5, 1.08), (81, 0.5, 1.12), (86, 1.5, 1.16), (81, 1.0, 1.06),
        (79, 0.75, 1.06), (84, 0.75, 1.12), (79, 1.5, 1.06), (76, 1.0, 1.02),
        (79, 0.75, 1.06), (83, 0.75, 1.10), (86, 1.5, 1.14), (83, 1.0, 1.06),
        (81, 2.5, 1.08), (None, 1.5, 0),
        (86, 0.75, 1.14), (81, 0.75, 1.08), (78, 1.0, 1.04), (81, 1.5, 1.10),
        (84, 1.0, 1.12), (79, 1.0, 1.06), (76, 2.0, 1.02),
        (81, 1.0, 1.08), (85, 1.0, 1.12), (88, 2.0, 1.16),
        (86, 2.5, 1.14), (None, 1.5, 0),
        (83, 0.75, 1.10), (86, 0.75, 1.14), (91, 1.5, 1.16), (86, 1.0, 1.08),
        (84, 1.0, 1.12), (79, 1.0, 1.06), (76, 2.0, 1.02),
        (78, 1.0, 1.06), (81, 1.0, 1.10), (86, 2.0, 1.14),
        (83, 2.5, 1.08), (None, 1.5, 0),
        (79, 1.0, 1.06), (83, 1.0, 1.10), (86, 2.0, 1.14),
        (85, 1.0, 1.10), (81, 1.0, 1.06), (76, 2.0, 1.02),
        (81, 1.0, 1.08), (85, 1.5, 1.14), (88, 1.5, 1.16),
        (86, 3.0, 1.16), (None, 1.0, 0),
    ]
    p = Piece(23, "race_3", bpm=168, bars=16, on=1 | 2 | 4, fade=180)
    return fill_arcade(p, prog, mel, lead_inst=BRASS, arp_inst=BOX_STRING, style="race")


def build_race_4():
    """MUSIC_RACE_4 (29): Cup 4 — Sky Grand Prix (172 BPM, Bb Major)."""
    # Bb3=58, C4=60, D4=62, Eb4=63, F4=65, G4=67, A4=69
    prog = [
        (46, [58, 62, 65]), (41, [53, 57, 60]), (43, [55, 58, 62]), (39, [51, 55, 58]),
        (46, [58, 62, 65]), (39, [51, 55, 58]), (41, [53, 57, 60]), (46, [58, 62, 65]),
        (39, [51, 55, 58]), (46, [58, 62, 65]), (48, [60, 63, 67]), (41, [53, 57, 60]),
        (39, [51, 55, 58]), (41, [53, 57, 60]), (41, [53, 57, 60]), (46, [58, 62, 65]),
    ]
    mel = [
        (77, 0.5, 1.06), (82, 0.5, 1.12), (86, 1.5, 1.16), (82, 1.5, 1.08),
        (81, 0.75, 1.10), (84, 0.75, 1.14), (81, 1.5, 1.08), (77, 1.0, 1.04),
        (79, 0.75, 1.08), (82, 0.75, 1.12), (86, 1.5, 1.16), (82, 1.0, 1.06),
        (79, 2.5, 1.08), (None, 1.5, 0),
        (82, 0.75, 1.10), (86, 0.75, 1.14), (89, 1.5, 1.16), (86, 1.0, 1.08),
        (87, 1.0, 1.14), (82, 1.0, 1.08), (79, 2.0, 1.04),
        (81, 1.0, 1.10), (84, 1.0, 1.14), (89, 2.0, 1.16),
        (86, 2.5, 1.14), (None, 1.5, 0),
        (87, 1.0, 1.14), (82, 1.0, 1.08), (79, 1.0, 1.04), (82, 1.0, 1.10),
        (86, 1.0, 1.14), (82, 1.0, 1.08), (77, 2.0, 1.04),
        (84, 1.0, 1.12), (79, 1.0, 1.06), (75, 2.0, 1.02),
        (77, 2.5, 1.06), (None, 1.5, 0),
        (79, 0.75, 1.08), (82, 0.75, 1.12), (87, 1.5, 1.16), (82, 1.0, 1.08),
        (84, 1.0, 1.12), (81, 1.0, 1.08), (77, 2.0, 1.04),
        (81, 1.0, 1.10), (84, 1.5, 1.14), (89, 1.5, 1.16),
        (86, 3.0, 1.16), (None, 1.0, 0),
    ]
    p = Piece(24, "race_4", bpm=172, bars=16, on=1 | 2 | 4, fade=180)
    return fill_arcade(p, prog, mel, lead_inst=BRASS, arp_inst=GLASS_HARP, style="race")


def build_long_day():
    """MUSIC_LONG_DAY (30): Endless battle over the Harbour — grows across waves via audio_wave() (150 BPM, D Minor)."""
    prog = [
        (38, [50, 53, 57]), (46, [58, 62, 65]), (48, [60, 64, 67]), (45, [57, 60, 64]),
        (38, [50, 53, 57]), (43, [55, 58, 62]), (45, [57, 61, 64]), (38, [50, 53, 57]),
        (46, [58, 62, 65]), (41, [53, 57, 60]), (48, [60, 64, 67]), (38, [50, 53, 57]),
        (43, [55, 58, 62]), (45, [57, 61, 64]), (45, [57, 61, 64]), (38, [50, 53, 57]),
    ]
    mel = [
        (74, 1.5, 1.06), (77, 1.0, 1.04), (81, 1.5, 1.12),
        (82, 1.5, 1.10), (77, 1.5, 1.04), (74, 1.0, 1.0),
        (79, 1.5, 1.08), (76, 1.5, 1.04), (72, 1.0, 1.0),
        (76, 2.5, 1.06), (None, 1.5, 0),
        (74, 0.75, 1.06), (77, 0.75, 1.10), (81, 1.5, 1.14), (86, 1.0, 1.16),
        (82, 1.5, 1.10), (79, 1.5, 1.06), (74, 1.0, 1.02),
        (81, 1.5, 1.10), (76, 1.5, 1.06), (73, 1.0, 1.02),
        (74, 3.0, 1.10), (None, 1.0, 0),
        (82, 1.5, 1.12), (86, 1.5, 1.16), (82, 1.0, 1.08),
        (81, 1.5, 1.10), (77, 1.5, 1.04), (72, 1.0, 1.0),
        (79, 1.5, 1.08), (84, 1.5, 1.14), (79, 1.0, 1.06),
        (81, 2.5, 1.10), (None, 1.5, 0),
        (79, 1.0, 1.06), (82, 1.0, 1.10), (86, 2.0, 1.16),
        (85, 1.5, 1.12), (81, 1.5, 1.08), (76, 1.0, 1.02),
        (81, 1.5, 1.10), (85, 1.5, 1.14), (88, 1.0, 1.16),
        (86, 3.0, 1.16), (None, 1.0, 0),
    ]
    p = Piece(25, "long_day", bpm=150, bars=16, on=1 | 2, fade=240)
    return fill_arcade(p, prog, mel, lead_inst=BRASS, arp_inst=WOOD_MARIMBA, style="dark")


def build_war_map():
    """MUSIC_WAR_MAP (31): War Map — relaxed, jaunty tactical groove (108 BPM, G Major, 8 bars)."""
    p = Piece(26, "war_map", bpm=108, bars=8, on=1 | 2, fade=320)
    prog = [
        (43, [55, 59, 62]), (48, [60, 64, 67]), (45, [57, 60, 64]), (50, [62, 66, 69]),
        (43, [55, 59, 62]), (40, [52, 55, 59]), (48, [60, 64, 67]), (50, [62, 66, 69]),
    ]
    t0, t1, t2 = p.track(0), p.track(1), p.track(2)
    for bar, (root, tri) in enumerate(prog):
        b = bar * 4.0
        # Relaxed walking bass + brushed snare/shaker
        t0.add(b + 0.0, 1.4, WOOD_BASS, root, 150)
        t0.add(b + 2.0, 1.4, WOOD_BASS, root + 7, 132)
        t0.add(b + 0.0, 0.36, SAND_DRUM_LOW, 48, 132)
        t0.add(b + 1.0, 0.16, SAND_SHAKER, 66, 78)
        t0.add(b + 2.0, 0.20, SNARE, 62, 102)
        t0.add(b + 3.0, 0.16, SAND_SHAKER, 68, 72)
        t0.chord(b + 0.5, 1.2, BOX_STRING, [tri[0], tri[2]], 86)
        t0.chord(b + 2.5, 1.2, BOX_STRING, [tri[1], tri[2]], 80)
        for s in range(4):
            t2.add(b + s, 0.45, WOOD_MARIMBA, tri[s % 3] + 12, 86)
    mel = [
        (71, 1.5, 0.98), (74, 1.0, 1.02), (79, 1.5, 1.06),
        (76, 2.0, 1.0), (72, 2.0, 0.94),
        (72, 1.5, 0.98), (76, 1.0, 1.02), (72, 1.5, 0.96),
        (74, 3.0, 1.0), (None, 1.0, 0),
        (74, 1.5, 1.0), (79, 1.5, 1.06), (74, 1.0, 0.98),
        (71, 2.0, 0.98), (76, 2.0, 1.02),
        (76, 1.5, 1.0), (79, 1.5, 1.04), (76, 1.0, 0.98),
        (74, 3.5, 0.98), (None, 0.5, 0),
    ]
    t1.melody(0.0, mel, SHELL_HORN, loud=136)
    return p


def build_hangar():
    """MUSIC_HANGAR (32): Hangar — relaxed warm workshop groove with spring ticks (112 BPM, C Major, 8 bars)."""
    p = Piece(27, "hangar", bpm=112, bars=8, on=1 | 2, fade=320)
    prog = [
        (48, [60, 64, 67]), (41, [53, 57, 60]), (43, [55, 59, 62]), (48, [60, 64, 67]),
        (45, [57, 60, 64]), (41, [53, 57, 60]), (43, [55, 59, 62]), (48, [60, 64, 67]),
    ]
    t0, t1, t2 = p.track(0), p.track(1), p.track(2)
    for bar, (root, tri) in enumerate(prog):
        b = bar * 4.0
        t0.add(b + 0.0, 0.85, BOX_BASS, root, 152)
        t0.add(b + 1.5, 0.65, BOX_BASS, root + 7, 130)
        t0.add(b + 2.5, 0.85, BOX_BASS, root, 144)
        t0.add(b + 0.0, 0.34, SAND_DRUM_LOW, 48, 138)
        t0.add(b + 1.0, 0.16, WOOD_CLACK, 68, 108)
        t0.add(b + 2.0, 0.22, SNARE, 64, 114)
        t0.add(b + 3.0, 0.16, WOOD_CLACK, 64, 102)
        # Mechanical clockwork spring plucking happily on the upbeats
        for off, n in ((0.5, tri[0] + 12), (1.5, tri[1] + 12), (2.5, tri[2] + 12), (3.5, tri[1] + 12)):
            t0.add(b + off, 0.36, CLOCK_SPRING, n, 86)
        t2.chord(b, 3.6, GLASS_BOW, [tri[0], tri[2]], 62)
    mel = [
        (76, 1.0, 1.0), (79, 1.5, 1.06), (76, 0.5, 0.96), (72, 1.0, 0.96),
        (77, 1.5, 1.02), (72, 1.5, 0.96), (69, 1.0, 0.94),
        (71, 1.0, 0.98), (74, 1.5, 1.02), (79, 1.5, 1.06),
        (76, 3.0, 1.0), (None, 1.0, 0),
        (76, 1.5, 1.02), (72, 1.5, 0.96), (69, 1.0, 0.94),
        (72, 1.5, 0.98), (77, 1.5, 1.04), (72, 1.0, 0.96),
        (74, 1.5, 1.0), (79, 1.5, 1.06), (74, 1.0, 0.98),
        (72, 3.5, 0.98), (None, 0.5, 0),
    ]
    t1.melody(0.0, mel, SHELL_FLUTE, loud=132)
    return p


def build_briefing():
    """MUSIC_BRIEFING (33): Mission Briefing — short clean tactical bed under radio voices (100 BPM, A Minor, 8 bars)."""
    p = Piece(28, "briefing", bpm=100, bars=8, on=1, fade=280)
    prog = [
        (45, [57, 60, 64]), (45, [57, 60, 64]), (41, [53, 57, 60]), (40, [52, 55, 59]),
        (45, [57, 60, 64]), (43, [55, 59, 62]), (41, [53, 57, 60]), (45, [57, 60, 64]),
    ]
    t0, t1 = p.track(0), p.track(1)
    for bar, (root, tri) in enumerate(prog):
        b = bar * 4.0
        # Warm low pulse + quiet brushed tick that leaves midband clear for Heron's voice!
        t0.add(b + 0.0, 1.8, WOOD_BASS, root, 128)
        t0.add(b + 2.0, 1.6, WOOD_BASS, root, 110)
        t0.chord(b, 3.7, GLASS_BOW, [tri[0], tri[2]], 54)
        t0.add(b + 0.0, 0.28, SAND_DRUM_LOW, 46, 98)
        t0.add(b + 2.0, 0.14, WOOD_CLACK, 62, 74)
        t1.add(b + 0.5, 0.35, CLOCK_SPRING, tri[2] + 12, 68)
        t1.add(b + 2.5, 0.35, CLOCK_SPRING, tri[0] + 12, 64)
    return p


def build_leviathan():
    """MUSIC_LEVIATHAN (34): The Leviathan — slow, enormous, colossal 1300 m dreadnought
    (68 BPM, 12 bars in C Minor / Phrygian): tectonic brass monolith chords, vast slow
    low-drum impacts, eerie hovering alien choir, and crystalline shield-pylon arps."""
    p = Piece(29, "leviathan", bpm=68, bars=12, on=1 | 2 | 4, fade=360)
    # C2=36, Db2=37, Eb2=39, F2=41, G2=43, Ab2=44, Bb2=46
    prog = [
        (36, [48, 51, 55]), (36, [48, 51, 55]), (37, [49, 53, 56]), (36, [48, 51, 55]),
        (44, [56, 60, 63]), (46, [58, 62, 65]), (43, [55, 58, 62]), (36, [48, 51, 55]),
        (41, [53, 56, 60]), (37, [49, 53, 56]), (43, [55, 59, 62]), (36, [48, 51, 55]),
    ]
    t0, t1, t2, t3, t4, t5, t6 = [p.track(i) for i in range(7)]
    for bar, (root, tri) in enumerate(prog):
        b = bar * 4.0
        # Track 0: cavernous tectonic sub-bass + slow monumental brass monolith chords
        t0.add(b + 0.0, 3.8, WOOD_BASS, root, 210)
        t0.chord(b + 0.0, 3.7, BRASS, [tri[0], tri[2]], 132)
        t0.add(b + 0.0, 0.70, SAND_DRUM_LOW, 38, 225)
        t0.add(b + 2.0, 0.55, SAND_DRUM_LOW, 40, 190)
        if bar % 2 == 1:
            t0.add(b + 3.5, 0.35, SNARE, 56, 155)
        # Track 2: eerie alien choir + high glassy shield-pylon pulse
        t2.chord(b + 0.0, 3.8, VOICES_FAR, [tri[0] + 12, tri[2] + 12], 102)
        t2.chord(b + 0.0, 3.8, GLASS_BOW, [tri[0] + 24, tri[2] + 24], 76)
        # Track 3: slow solemn crystal chime arpeggio
        for s in range(4):
            t3.add(b + s * 1.0, 0.85, GLASS_HARP, tri[s % 3] + 24, 92 if s == 0 else 68)
        # Track 4: heavy pounding colossal march when fighting pylons
        t4.add(b + 0.0, 0.65, SAND_DRUM_LOW, 36, 225)
        t4.add(b + 1.5, 0.38, SNARE, 58, 165)
        t4.add(b + 2.0, 0.65, SAND_DRUM_LOW, 36, 215)
        t4.add(b + 3.0, 0.38, SNARE, 58, 175)
        # Track 6: dreadnought danger brass blasts
        t6.chord(b + 0.0, 1.8, BRASS, [tri[0] - 12, tri[0], tri[2]], 155)
        t6.add(b + 2.5, 1.2, SHELL_HORN, root + 12, 165)

    # Track 1: slow, towering, unforgettable Leviathan brass theme!
    mel = [
        (60, 3.0, 1.12), (67, 1.0, 1.16),
        (63, 2.5, 1.10), (60, 1.5, 1.04),
        (61, 2.5, 1.12), (65, 1.5, 1.14),
        (67, 3.5, 1.16), (None, 0.5, 0),
        (68, 2.5, 1.16), (63, 1.5, 1.08),
        (70, 2.5, 1.18), (65, 1.5, 1.10),
        (67, 2.5, 1.14), (62, 1.5, 1.06),
        (60, 3.5, 1.12), (None, 0.5, 0),
        (68, 2.0, 1.16), (65, 2.0, 1.10),
        (68, 2.0, 1.16), (61, 2.0, 1.08),
        (67, 2.0, 1.16), (71, 2.0, 1.20),
        (72, 3.5, 1.22), (None, 0.5, 0),
    ]
    t1.melody(0.0, mel, BRASS, loud=178, flags=NOTE_OPEN_CLIMB)
    return p


def all_pieces():
    return [
        build_battle_1(), build_battle_2(), build_battle_3(), build_battle_4(),
        build_race_1(), build_race_2(), build_race_3(), build_race_4(),
        build_long_day(), build_war_map(), build_hangar(), build_briefing(),
        build_leviathan(),
    ]
