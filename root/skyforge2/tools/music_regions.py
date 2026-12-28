"""Regional music for SKYFORGE 2: Flats (4), Rocks (5), Last Sea (6),
Funnels (7), Stripes (8), Old Land (9), and High Sky (10)."""
from music_kit import (
    Piece, NOTE_OPEN_CLIMB,
    GLASS_BOW, GLASS_STRUCK, WOOD_MARIMBA, WOOD_BASS,
    SHELL_HORN, SHELL_FLUTE, BOX_STRING, BOX_BASS,
    VOICES_FAR, SAND_DRUM_LOW, SAND_DRUM_MID, WOOD_CLACK, SAND_SHAKER, GLASS_HARP,
)

# Helper to populate the standard 7 layers cleanly from a modal blueprint.
def fill_region(p, prog, melody_seq, lead_inst=SHELL_FLUTE, arp_inst=WOOD_MARIMBA,
                bass_inst=WOOD_BASS, pad_inst=GLASS_BOW, airy=False, driving=False):
    """Populate tracks 0..6 of a regional piece with zero harmonic clashes."""
    t0, t1, t2, t3, t4, t5, t6 = [p.track(i) for i in range(7)]
    bars = len(prog)

    for bar, (root, tri) in enumerate(prog):
        b = bar * 4.0
        # Track 0 (GLIDE): bass anchor + translucent bowed glass / voices bed
        t0.add(b, 3.7, bass_inst, root, 138 if airy else 155)
        if not airy and bar % 2 == 1:
            t0.add(b + 2.0, 1.8, bass_inst, root + 7, 118)
        t0.chord(b, 3.8, pad_inst, [tri[0], tri[2]], 64 if airy else 74)
        if bar % 2 == 0:
            t0.add(b, 2.6, GLASS_STRUCK, tri[2] + 12, 86)

        # Track 1 (FAST): quick light interlocking pattern + gentle shaker
        pat = [tri[0] + 12, tri[1] + 12, tri[2] + 12, tri[1] + 12,
               tri[2] + 12, tri[0] + 24, tri[2] + 12, tri[1] + 12]
        for s, n in enumerate(pat):
            if airy and s % 2 == 1:
                continue
            t1.add(b + s * 0.5, 0.34, arp_inst, n, 106 if s % 4 == 0 else 74)
        if not airy:
            for s in range(8):
                t1.add(b + s * 0.5, 0.16, SAND_SHAKER, 62 + (s % 2) * 4, 72 if s % 2 == 0 else 44)

        # Track 2 (LOW): close resonant plucked box-string momentum
        riff = [(0.0, tri[0] + 12, 118), (0.75, tri[2] + 12, 90), (1.5, tri[1] + 12, 105),
                (2.0, tri[0] + 12, 110), (2.75, tri[2] + 12, 92), (3.5, tri[1] + 12, 98)]
        for off, n, ld in riff:
            if airy and off in (0.75, 2.75):
                continue
            t2.add(b + off, 0.44, BOX_STRING, n, ld)

        # Track 4 (WORK): hand drums on damp sand
        if driving:
            t4.add(b + 0.0, 0.42, SAND_DRUM_LOW, 48, 180)
            t4.add(b + 1.0, 0.32, SAND_DRUM_MID, 60, 145)
            t4.add(b + 1.5, 0.35, SAND_DRUM_LOW, 48, 152)
            t4.add(b + 2.0, 0.36, SAND_DRUM_MID, 64, 158)
            t4.add(b + 2.5, 0.25, WOOD_CLACK, 65, 128)
            t4.add(b + 3.0, 0.34, SAND_DRUM_LOW, 48, 160)
            t4.add(b + 3.5, 0.28, SAND_DRUM_MID, 62, 142)
        else:
            t4.add(b + 0.0, 0.45, SAND_DRUM_LOW, 48, 165)
            t4.add(b + 1.5, 0.35, SAND_DRUM_LOW, 48, 132)
            t4.add(b + 2.0, 0.38, SAND_DRUM_MID, 60, 145)
            t4.add(b + 3.0, 0.22, WOOD_CLACK, 64, 118)
            t4.add(b + 3.5, 0.30, SAND_DRUM_MID, 62, 125)

        # Track 5 (FOUND): distant small voices & delicate glass harp
        if bar % 2 == 0:
            t5.chord(b, 3.7, VOICES_FAR, [tri[0] + 12, tri[2] + 12], 84)
            t5.add(b + 1.5, 2.2, GLASS_HARP, tri[2] + 12, 92)

        # Track 6 (DANGER): low blown shell warning pulse
        t6.add(b, 1.8, SHELL_HORN, root + 12, 138)
        t6.add(b + 2.5, 1.0, SAND_DRUM_LOW, 44, 158)

    # Track 3 (CLIMB): soaring modal melody + upward opening glass shimmer
    t3.melody(0.0, melody_seq, lead_inst, loud=154, flags=NOTE_OPEN_CLIMB)
    for bar in range(0, bars, 2):
        b = bar * 4.0
        tri = prog[bar][1]
        t3.chord(b, 3.6, GLASS_BOW, [tri[0] + 12, tri[2] + 12], 54)
    return p


def build_flats():
    """MUSIC_FLATS (4): mirror horizon, glassy ripples in A Lydian (112 BPM, 12 bars)."""
    # A3=57, B3=59, C#4=61, D#4=63, E4=64, F#4=66, G#4=68
    prog = [
        (45, [57, 61, 64]), (49, [61, 64, 68]), (47, [59, 63, 66]), (45, [57, 61, 64]),
        (54, [57, 61, 66]), (52, [59, 64, 68]), (47, [59, 63, 66]), (45, [57, 61, 64]),
        (50, [57, 62, 66]), (52, [59, 64, 68]), (54, [57, 61, 66]), (45, [57, 61, 64]),
    ]
    mel = [
        (69, 2.0, 1.0), (76, 1.5, 1.06), (73, 0.5, 0.94),
        (76, 2.0, 1.0), (73, 2.0, 0.94),
        (75, 1.5, 1.0), (73, 0.5, 0.96), (78, 2.0, 1.04),
        (76, 3.0, 0.96), (None, 1.0, 0),
        (81, 1.5, 1.06), (78, 1.5, 0.98), (76, 1.0, 0.94),
        (76, 1.5, 0.98), (73, 0.5, 0.94), (71, 2.0, 0.92),
        (75, 2.0, 0.98), (78, 2.0, 1.02),
        (76, 3.0, 0.95), (None, 1.0, 0),
        (74, 1.5, 0.98), (76, 0.5, 0.96), (78, 2.0, 1.02),
        (76, 1.5, 0.98), (73, 0.5, 0.94), (71, 2.0, 0.94),
        (73, 2.0, 0.98), (76, 2.0, 1.0),
        (69, 3.5, 0.92), (None, 0.5, 0),
    ]
    p = Piece(4, "flats", bpm=112, bars=12, on=1 | 2 | 8, fade=400)
    return fill_region(p, prog, mel, lead_inst=SHELL_FLUTE, arp_inst=GLASS_HARP, bass_inst=BOX_BASS)


def build_rocks():
    """MUSIC_ROCKS (5): dark tidal shelves & high rock pools in E Dorian (104 BPM, 12 bars)."""
    # E3=52, F#3=54, G3=55, A3=57, B3=59, C#4=61, D4=62
    prog = [
        (40, [52, 55, 59]), (45, [57, 61, 64]), (47, [59, 62, 66]), (40, [52, 55, 59]),
        (43, [55, 59, 62]), (45, [57, 61, 64]), (42, [54, 57, 61]), (40, [52, 55, 59]),
        (47, [59, 62, 66]), (45, [57, 61, 64]), (43, [55, 59, 62]), (40, [52, 55, 59]),
    ]
    mel = [
        (64, 1.5, 1.0), (71, 1.5, 1.06), (69, 1.0, 0.96),
        (73, 2.0, 1.02), (69, 2.0, 0.95),
        (74, 1.5, 1.05), (73, 0.5, 0.96), (71, 2.0, 0.98),
        (67, 3.0, 0.92), (None, 1.0, 0),
        (67, 1.5, 0.98), (71, 1.5, 1.02), (74, 1.0, 1.04),
        (73, 2.0, 1.0), (69, 2.0, 0.95),
        (71, 1.5, 0.98), (69, 0.5, 0.94), (66, 2.0, 0.94),
        (64, 3.0, 0.92), (None, 1.0, 0),
        (71, 1.5, 1.02), (74, 1.5, 1.06), (76, 1.0, 1.08),
        (73, 2.0, 1.0), (69, 2.0, 0.96),
        (71, 1.5, 0.98), (67, 1.5, 0.94), (69, 1.0, 0.92),
        (64, 3.5, 0.90), (None, 0.5, 0),
    ]
    p = Piece(5, "rocks", bpm=104, bars=12, on=1 | 2 | 8, fade=400)
    return fill_region(p, prog, mel, lead_inst=SHELL_HORN, arp_inst=WOOD_MARIMBA, bass_inst=WOOD_BASS)


def build_last_sea():
    """MUSIC_LAST_SEA (6): black forest & driftwood line in B Dorian (108 BPM, 12 bars)."""
    # B3=59, C#4=61, D4=62, E4=64, F#4=66, G#4=68, A4=69
    prog = [
        (47, [59, 62, 66]), (52, [64, 68, 71]), (45, [57, 61, 64]), (47, [59, 62, 66]),
        (50, [62, 66, 69]), (52, [64, 68, 71]), (49, [61, 64, 68]), (47, [59, 62, 66]),
        (45, [57, 61, 64]), (50, [62, 66, 69]), (52, [64, 68, 71]), (47, [59, 62, 66]),
    ]
    mel = [
        (71, 2.0, 1.0), (78, 1.5, 1.06), (76, 0.5, 0.96),
        (76, 2.0, 1.0), (71, 2.0, 0.94),
        (73, 1.5, 0.98), (76, 1.5, 1.02), (73, 1.0, 0.94),
        (71, 3.0, 0.94), (None, 1.0, 0),
        (74, 1.5, 1.0), (78, 1.5, 1.06), (81, 1.0, 1.08),
        (80, 2.0, 1.02), (76, 2.0, 0.96),
        (76, 1.5, 0.98), (73, 1.5, 0.94), (71, 1.0, 0.94),
        (71, 3.0, 0.92), (None, 1.0, 0),
        (69, 1.5, 0.96), (73, 1.5, 1.0), (76, 1.0, 1.02),
        (78, 2.0, 1.04), (74, 2.0, 0.96),
        (76, 2.0, 1.0), (71, 2.0, 0.94),
        (71, 3.5, 0.90), (None, 0.5, 0),
    ]
    p = Piece(6, "last_sea", bpm=108, bars=12, on=1 | 2 | 8, fade=400)
    return fill_region(p, prog, mel, lead_inst=SHELL_HORN, arp_inst=BOX_STRING, bass_inst=WOOD_BASS)


def build_funnels():
    """MUSIC_FUNNELS (7): dry shifting sand dunes & pits in D Dorian/Phrygian (116 BPM, 12 bars)."""
    # D3=50, F3=53, G3=55, A3=57, Bb3=58, C4=60
    prog = [
        (50, [62, 65, 69]), (48, [60, 64, 67]), (46, [58, 62, 65]), (45, [57, 60, 64]),
        (50, [62, 65, 69]), (46, [58, 62, 65]), (48, [60, 64, 67]), (50, [62, 65, 69]),
        (53, [65, 69, 72]), (48, [60, 64, 67]), (46, [58, 62, 65]), (50, [62, 65, 69]),
    ]
    mel = [
        (74, 1.5, 1.02), (77, 1.5, 1.06), (81, 1.0, 1.08),
        (79, 2.0, 1.0), (76, 2.0, 0.96),
        (74, 1.5, 1.0), (77, 1.5, 1.02), (74, 1.0, 0.95),
        (72, 3.0, 0.94), (None, 1.0, 0),
        (74, 1.0, 0.98), (77, 1.0, 1.02), (81, 2.0, 1.06),
        (77, 1.5, 1.0), (74, 1.5, 0.96), (70, 1.0, 0.94),
        (72, 1.5, 0.98), (76, 1.5, 1.02), (79, 1.0, 1.04),
        (74, 3.0, 0.96), (None, 1.0, 0),
        (77, 1.5, 1.02), (81, 1.5, 1.06), (84, 1.0, 1.08),
        (79, 2.0, 1.0), (76, 2.0, 0.96),
        (74, 2.0, 0.98), (70, 2.0, 0.94),
        (74, 3.5, 0.92), (None, 0.5, 0),
    ]
    p = Piece(7, "funnels", bpm=116, bars=12, on=1 | 2 | 4 | 8, fade=360)
    return fill_region(p, prog, mel, lead_inst=SHELL_HORN, arp_inst=WOOD_MARIMBA, bass_inst=BOX_BASS)


def build_stripes():
    """MUSIC_STRIPES (8): woven plain at high noon in G Mixolydian (124 BPM, 12 bars)."""
    # G3=55, A3=57, B3=59, C4=60, D4=62, E4=64, F4=65
    prog = [
        (43, [55, 59, 62]), (41, [53, 57, 60]), (48, [60, 64, 67]), (43, [55, 59, 62]),
        (45, [57, 60, 64]), (48, [60, 64, 67]), (50, [62, 65, 69]), (43, [55, 59, 62]),
        (41, [53, 57, 60]), (43, [55, 59, 62]), (48, [60, 64, 67]), (43, [55, 59, 62]),
    ]
    mel = [
        (74, 1.0, 1.0), (79, 1.5, 1.06), (76, 0.5, 0.96), (74, 1.0, 0.96),
        (72, 1.5, 0.98), (74, 0.5, 0.96), (77, 2.0, 1.04),
        (76, 1.5, 1.0), (79, 1.5, 1.05), (76, 1.0, 0.96),
        (74, 3.0, 0.94), (None, 1.0, 0),
        (72, 1.0, 0.98), (76, 1.0, 1.02), (79, 2.0, 1.06),
        (76, 1.5, 1.0), (74, 0.5, 0.95), (72, 2.0, 0.96),
        (74, 1.5, 1.0), (77, 1.5, 1.04), (81, 1.0, 1.08),
        (79, 3.0, 0.98), (None, 1.0, 0),
        (77, 1.5, 1.02), (74, 1.5, 0.96), (72, 1.0, 0.94),
        (74, 1.5, 1.0), (79, 2.5, 1.04),
        (76, 2.0, 1.0), (72, 2.0, 0.94),
        (74, 3.5, 0.92), (None, 0.5, 0),
    ]
    p = Piece(8, "stripes", bpm=124, bars=12, on=1 | 2 | 4 | 8, fade=340)
    return fill_region(p, prog, mel, lead_inst=SHELL_FLUTE, arp_inst=WOOD_MARIMBA, bass_inst=BOX_BASS)


def build_old_land():
    """MUSIC_OLD_LAND (9): grass dunes & nostalgia in C Ionian/Lydian (96 BPM, 12 bars)."""
    # C3=48, D3=50, E3=52, F3=53, G3=55, A3=57, B3=59
    prog = [
        (48, [60, 64, 67]), (45, [57, 60, 64]), (41, [53, 57, 60]), (43, [55, 59, 62]),
        (48, [60, 64, 67]), (43, [55, 59, 62]), (45, [57, 60, 64]), (41, [53, 57, 60]),
        (48, [60, 64, 67]), (41, [53, 57, 60]), (43, [55, 59, 62]), (48, [60, 64, 67]),
    ]
    mel = [
        (72, 1.5, 0.98), (79, 1.5, 1.06), (76, 1.0, 0.96),
        (76, 2.0, 0.98), (72, 2.0, 0.94),
        (74, 1.5, 0.98), (72, 0.5, 0.94), (69, 2.0, 0.94),
        (71, 3.0, 0.94), (None, 1.0, 0),
        (72, 1.5, 0.98), (76, 1.5, 1.02), (79, 1.0, 1.06),
        (79, 2.0, 1.02), (74, 2.0, 0.96),
        (76, 1.5, 1.0), (72, 1.5, 0.94), (69, 1.0, 0.92),
        (69, 3.0, 0.90), (None, 1.0, 0),
        (76, 1.5, 1.0), (79, 1.5, 1.06), (84, 1.0, 1.08),
        (81, 2.0, 1.02), (77, 2.0, 0.96),
        (79, 2.0, 1.0), (74, 2.0, 0.95),
        (72, 3.5, 0.92), (None, 0.5, 0),
    ]
    p = Piece(9, "old_land", bpm=96, bars=12, on=1 | 8 | 32, fade=440)
    return fill_region(p, prog, mel, lead_inst=SHELL_HORN, arp_inst=BOX_STRING,
                       bass_inst=WOOD_BASS, pad_inst=VOICES_FAR, airy=True)


def build_high_sky():
    """MUSIC_HIGH_SKY (10): very high altitude — sparse bowed glass, harp, far bells (88 BPM, 8 bars)."""
    prog = [
        (50, [62, 69, 74]), (45, [57, 64, 69]), (47, [59, 66, 71]), (50, [62, 69, 74]),
        (43, [55, 62, 67]), (45, [57, 64, 69]), (50, [62, 69, 74]), (50, [62, 69, 74]),
    ]
    mel = [
        (81, 3.0, 0.96), (86, 1.0, 1.0),
        (85, 2.0, 0.94), (81, 2.0, 0.90),
        (83, 3.0, 0.96), (78, 1.0, 0.90),
        (81, 3.5, 0.92), (None, 0.5, 0),
        (79, 2.0, 0.94), (83, 2.0, 0.98),
        (81, 2.0, 0.95), (76, 2.0, 0.90),
        (78, 2.0, 0.94), (81, 2.0, 0.96),
        (74, 3.5, 0.88), (None, 0.5, 0),
    ]
    p = Piece(10, "high_sky", bpm=88, bars=8, on=1 | 8 | 32, fade=500)
    return fill_region(p, prog, mel, lead_inst=GLASS_HARP, arp_inst=GLASS_STRUCK,
                       bass_inst=GLASS_BOW, pad_inst=GLASS_BOW, airy=True)


def all_pieces():
    return [
        build_flats(), build_rocks(), build_last_sea(),
        build_funnels(), build_stripes(), build_old_land(), build_high_sky(),
    ]
