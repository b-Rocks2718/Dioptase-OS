"""Music for each of the five giant/boss encounters in SKYFORGE 2:
  11 MUSIC_MOUTH    - the Maw (funnel ambush, pulsing drums & deep horn)
  12 MUSIC_TOWER    - the Strider (heavy carapace march & horn)
  13 MUSIC_BELL     - the Lantern (luminous river journey at dusk)
  14 MUSIC_QUEEN    - the Brood Queen (darting bright polyrhythms)
  15 MUSIC_TIN_KING - the Watcher (bittersweet 3/4 mechanical waltz)
"""
from music_kit import (
    Piece, NOTE_OPEN_CLIMB,
    GLASS_BOW, GLASS_STRUCK, WOOD_MARIMBA, WOOD_BASS,
    SHELL_HORN, SHELL_FLUTE, BOX_STRING, BOX_BASS,
    VOICES_FAR, SAND_DRUM_LOW, SAND_DRUM_MID, WOOD_CLACK, SAND_SHAKER,
    GLASS_HARP, CLOCK_SPRING,
)


def build_mouth():
    """MUSIC_MOUTH (11): funnel ambush in D Phrygian (126 BPM, 8 bars)."""
    p = Piece(11, "mouth", bpm=126, bars=8, on=1 | 2 | 16 | 64, fade=260)
    prog = [
        (38, [50, 53, 57]), (39, [51, 55, 58]), (38, [50, 53, 57]), (43, [55, 58, 62]),
        (38, [50, 53, 57]), (41, [53, 57, 60]), (39, [51, 55, 58]), (38, [50, 53, 57]),
    ]
    t0, t1, t2, t3, t4, t5, t6 = [p.track(i) for i in range(7)]
    for bar, (root, tri) in enumerate(prog):
        b = bar * 4.0
        t0.add(b, 1.6, WOOD_BASS, root, 180)
        t0.add(b + 2.0, 1.6, WOOD_BASS, root, 165)
        t0.chord(b, 3.6, GLASS_BOW, [tri[0], tri[2]], 72)
        # Quick shifting-sand marimba
        pat = [tri[0] + 12, tri[2] + 12, tri[1] + 12, tri[0] + 12, tri[2] + 12, tri[1] + 12, tri[0] + 24, tri[2] + 12]
        for s, n in enumerate(pat):
            t1.add(b + s * 0.5, 0.30, WOOD_MARIMBA, n, 118 if s % 2 == 0 else 84)
            t1.add(b + s * 0.5, 0.14, SAND_SHAKER, 66, 92 if s % 2 == 0 else 58)
        # Close taut box string
        for off in (0.0, 1.5, 2.5, 3.5):
            t2.add(b + off, 0.35, BOX_STRING, tri[0] + 12, 130)
        # Heavy pulsing hand drums
        t4.add(b + 0.0, 0.40, SAND_DRUM_LOW, 44, 195)
        t4.add(b + 0.75, 0.30, SAND_DRUM_MID, 58, 145)
        t4.add(b + 1.5, 0.40, SAND_DRUM_LOW, 44, 175)
        t4.add(b + 2.0, 0.32, SAND_DRUM_MID, 62, 165)
        t4.add(b + 2.5, 0.22, WOOD_CLACK, 64, 145)
        t4.add(b + 3.0, 0.40, SAND_DRUM_LOW, 44, 185)
        t4.add(b + 3.5, 0.28, SAND_DRUM_MID, 60, 155)
        # Danger horn calls
        t6.add(b, 1.8, SHELL_HORN, root + 24, 168)
        if bar % 2 == 1:
            t5.add(b, 2.2, GLASS_STRUCK, tri[2] + 12, 108)
    mel = [
        (62, 1.5, 1.05), (65, 1.0, 1.02), (69, 1.5, 1.08),
        (67, 1.5, 1.04), (63, 1.5, 1.0), (65, 1.0, 0.98),
        (65, 1.5, 1.02), (69, 1.5, 1.08), (67, 1.0, 1.04),
        (67, 3.0, 1.0), (None, 1.0, 0),
        (74, 1.5, 1.08), (72, 1.0, 1.02), (69, 1.5, 1.04),
        (65, 1.5, 1.0), (69, 1.5, 1.04), (72, 1.0, 1.06),
        (70, 1.5, 1.04), (67, 1.5, 1.0), (63, 1.0, 0.98),
        (62, 3.5, 1.0), (None, 0.5, 0),
    ]
    t3.melody(0.0, mel, SHELL_HORN, loud=172, flags=NOTE_OPEN_CLIMB)
    return p


def build_tower():
    """MUSIC_TOWER (12): the Strider — lumbering heavy march in C Dorian (104 BPM, 8 bars)."""
    p = Piece(12, "tower", bpm=104, bars=8, on=1 | 4 | 16 | 64, fade=280)
    prog = [
        (36, [48, 51, 55]), (41, [53, 57, 60]), (39, [51, 55, 58]), (43, [55, 58, 62]),
        (36, [48, 51, 55]), (46, [58, 62, 65]), (41, [53, 57, 60]), (36, [48, 51, 55]),
    ]
    t0, t1, t2, t3, t4, t5, t6 = [p.track(i) for i in range(7)]
    for bar, (root, tri) in enumerate(prog):
        b = bar * 4.0
        # Heavy lumbering bass tread on 1 and 3
        t0.add(b + 0.0, 1.6, WOOD_BASS, root, 195)
        t0.add(b + 2.0, 1.6, WOOD_BASS, root + 7, 175)
        t0.chord(b, 3.7, GLASS_BOW, [tri[0] + 12, tri[2] + 12], 70)
        # Quick wooden town-chatter when fast
        for s in range(8):
            t1.add(b + s * 0.5, 0.28, WOOD_MARIMBA, tri[s % 3] + 24, 102 if s % 2 == 0 else 72)
        # Plucked low box-string march
        t2.add(b + 0.0, 0.6, BOX_BASS, root + 12, 148)
        t2.add(b + 1.0, 0.4, BOX_STRING, tri[2] + 12, 118)
        t2.add(b + 2.0, 0.6, BOX_BASS, root + 12, 140)
        t2.add(b + 3.0, 0.4, BOX_STRING, tri[1] + 12, 112)
        # Giant marching drum & shell clack
        t4.add(b + 0.0, 0.55, SAND_DRUM_LOW, 42, 205)
        t4.add(b + 1.0, 0.22, WOOD_CLACK, 60, 155)
        t4.add(b + 2.0, 0.55, SAND_DRUM_LOW, 42, 195)
        t4.add(b + 2.75, 0.28, SAND_DRUM_MID, 58, 150)
        t4.add(b + 3.5, 0.22, WOOD_CLACK, 64, 165)
        # Deep shell horn blasts
        t6.add(b + 0.0, 2.2, SHELL_HORN, root + 12, 172)
        if bar % 2 == 0:
            t5.chord(b, 3.6, VOICES_FAR, [tri[0] + 24, tri[2] + 24], 80)
    mel = [
        (60, 1.5, 1.04), (63, 1.0, 1.0), (67, 1.5, 1.08),
        (69, 2.0, 1.06), (65, 2.0, 0.98),
        (67, 1.5, 1.04), (63, 1.5, 1.0), (65, 1.0, 0.96),
        (62, 3.0, 0.98), (None, 1.0, 0),
        (67, 1.5, 1.06), (72, 1.5, 1.10), (70, 1.0, 1.02),
        (70, 2.0, 1.04), (65, 2.0, 0.98),
        (69, 2.0, 1.02), (65, 1.0, 0.98), (63, 1.0, 0.96),
        (60, 3.5, 1.02), (None, 0.5, 0),
    ]
    t3.melody(0.0, mel, SHELL_HORN, loud=174, flags=NOTE_OPEN_CLIMB)
    return p


def build_bell():
    """MUSIC_BELL (13): the Lantern — luminous river journey at dusk!
    92 BPM, 12 bars in G Lydian: bowed glass, glass harp, warm dusk flute, far choir."""
    p = Piece(13, "bell", bpm=92, bars=12, on=1 | 2 | 8 | 32, fade=480)
    # G3=55, A3=57, B3=59, C#4=61, D4=62, E4=64, F#4=66
    prog = [
        (43, [55, 59, 62]), (45, [57, 61, 64]), (47, [59, 62, 66]), (43, [55, 59, 62]),
        (52, [59, 64, 67]), (45, [57, 61, 64]), (50, [62, 66, 69]), (43, [55, 59, 62]),
        (47, [59, 62, 66]), (45, [57, 61, 64]), (43, [55, 59, 62]), (43, [55, 59, 62]),
    ]
    t0, t1, t2, t3, t4, t5, t6 = [p.track(i) for i in range(7)]
    for bar, (root, tri) in enumerate(prog):
        b = bar * 4.0
        # Gentle glowing river current (bowed glass + warm wood bass)
        t0.add(b, 3.8, WOOD_BASS, root, 138)
        t0.chord(b, 3.9, GLASS_BOW, [tri[0], tri[1], tri[2]], 74)
        # Rippling water-lantern glass harp arpeggios
        arp = [tri[0] + 12, tri[2] + 12, tri[1] + 12, tri[0] + 24, tri[2] + 12, tri[1] + 12]
        for s, n in enumerate(arp):
            t1.add(b + s * (4.0 / 6.0), 0.62, GLASS_HARP, n, 92 if s % 3 == 0 else 72)
        # Soft plucked box string drifting with the current
        t2.add(b + 0.0, 1.8, BOX_STRING, tri[0] + 12, 92)
        t2.add(b + 2.0, 1.8, BOX_STRING, tri[2] + 12, 86)
        # Gentle distant hand-drum heartbeat when cutting channel ahead of the Bell
        t4.add(b + 0.0, 0.5, SAND_DRUM_LOW, 48, 135)
        t4.add(b + 2.5, 0.4, SAND_DRUM_MID, 60, 108)
        # Dusk village choir singing warmly from the riverbanks
        t5.chord(b, 3.8, VOICES_FAR, [tri[0] + 12, tri[2] + 12], 96)
        if bar % 2 == 0:
            t5.add(b + 1.0, 2.8, GLASS_STRUCK, tri[2] + 12, 95)
        t6.chord(b, 3.6, GLASS_BOW, [tri[0] + 12, tri[2] + 12], 82)
    # Long, tender dusk river melody (warm shell flute + glowing glass)
    mel = [
        (71, 2.0, 0.96), (74, 1.5, 1.02), (71, 0.5, 0.94),
        (73, 2.0, 0.98), (69, 2.0, 0.92),
        (71, 1.5, 0.98), (74, 1.5, 1.04), (78, 1.0, 1.06),
        (74, 3.0, 0.98), (None, 1.0, 0),
        (76, 2.0, 1.02), (79, 1.5, 1.06), (76, 0.5, 0.96),
        (73, 2.0, 0.98), (76, 2.0, 1.02),
        (78, 2.0, 1.06), (81, 2.0, 1.08),
        (79, 3.0, 1.0), (None, 1.0, 0),
        (78, 1.5, 1.02), (74, 1.5, 0.98), (71, 1.0, 0.94),
        (73, 2.0, 0.98), (69, 2.0, 0.94),
        (71, 2.0, 0.96), (74, 2.0, 1.0),
        (71, 3.5, 0.92), (None, 0.5, 0),
    ]
    t3.melody(0.0, mel, SHELL_FLUTE, loud=148, flags=NOTE_OPEN_CLIMB)
    return p


def build_queen():
    """MUSIC_QUEEN (14): the Brood Queen — darting bright polyrhythms in E Dorian (138 BPM, 8 bars)."""
    p = Piece(14, "queen", bpm=138, bars=8, on=1 | 2 | 4 | 16 | 64, fade=240)
    prog = [
        (40, [52, 55, 59]), (42, [54, 57, 61]), (43, [55, 59, 62]), (45, [57, 61, 64]),
        (40, [52, 55, 59]), (47, [59, 62, 66]), (45, [57, 61, 64]), (40, [52, 55, 59]),
    ]
    t0, t1, t2, t3, t4, t5, t6 = [p.track(i) for i in range(7)]
    for bar, (root, tri) in enumerate(prog):
        b = bar * 4.0
        for s in range(4):
            t0.add(b + s, 0.7, BOX_BASS, root if s % 2 == 0 else root + 7, 155 if s == 0 else 125)
        # Darting fast 3-against-4 marimba & glass sparkles
        for s in range(8):
            t1.add(b + s * 0.5, 0.25, WOOD_MARIMBA, tri[(s * 2) % 3] + 24, 118 if s % 3 == 0 else 80)
            t1.add(b + s * 0.5, 0.14, SAND_SHAKER, 68 + (s % 2) * 4, 86 if s % 3 == 0 else 52)
        for off in (0.0, 0.75, 1.5, 2.25, 3.0):
            t2.add(b + off, 0.32, BOX_STRING, tri[1] + 12, 122)
        t4.add(b + 0.0, 0.35, SAND_DRUM_LOW, 48, 185)
        t4.add(b + 0.75, 0.25, WOOD_CLACK, 68, 140)
        t4.add(b + 1.5, 0.30, SAND_DRUM_MID, 64, 165)
        t4.add(b + 2.25, 0.25, WOOD_CLACK, 71, 148)
        t4.add(b + 3.0, 0.35, SAND_DRUM_LOW, 48, 180)
        t4.add(b + 3.5, 0.25, SAND_DRUM_MID, 67, 158)
        t5.add(b, 1.2, GLASS_STRUCK, tri[2] + 24, 112)
        t6.add(b, 1.4, SHELL_HORN, root + 24, 155)
    mel = [
        (76, 0.75, 1.05), (79, 0.75, 1.08), (76, 0.5, 0.98), (74, 1.0, 1.0), (71, 1.0, 0.96),
        (73, 0.75, 1.02), (76, 0.75, 1.06), (78, 1.5, 1.08), (73, 1.0, 0.98),
        (74, 0.75, 1.02), (79, 0.75, 1.08), (83, 1.5, 1.10), (79, 1.0, 1.0),
        (81, 2.0, 1.06), (76, 2.0, 0.98),
        (76, 0.75, 1.05), (79, 0.75, 1.08), (83, 1.5, 1.10), (79, 1.0, 1.02),
        (78, 1.0, 1.04), (83, 1.0, 1.08), (86, 2.0, 1.12),
        (81, 1.5, 1.06), (76, 1.5, 1.0), (73, 1.0, 0.96),
        (76, 3.0, 1.04), (None, 1.0, 0),
    ]
    t3.melody(0.0, mel, SHELL_FLUTE, loud=165, flags=NOTE_OPEN_CLIMB)
    return p


def build_tin_king():
    """MUSIC_TIN_KING (15): the Watcher — mechanical 3/4 waltz (114 BPM, 16 bars, A minor / C major)."""
    p = Piece(15, "tin_king", bpm=114, bars=16, beats_per_bar=3, on=1 | 2 | 8 | 16 | 64, fade=300)
    # 16 bars of 3/4 waltz: Am | Em | F | C | Dm | Am | E7(no clash: E-G#-B) | Am (x2)
    prog = [
        (45, [57, 60, 64]), (40, [52, 55, 59]), (41, [53, 57, 60]), (48, [60, 64, 67]),
        (50, [62, 65, 69]), (45, [57, 60, 64]), (40, [52, 56, 59]), (45, [57, 60, 64]),
        (41, [53, 57, 60]), (48, [60, 64, 67]), (43, [55, 59, 62]), (45, [57, 60, 64]),
        (50, [62, 65, 69]), (45, [57, 60, 64]), (40, [52, 56, 59]), (45, [57, 60, 64]),
    ]
    t0, t1, t2, t3, t4, t5, t6 = [p.track(i) for i in range(7)]
    for bar, (root, tri) in enumerate(prog):
        b = bar * 3.0
        # Classic clockwork waltz OOM-pah-pah: wood bass on 1, clockwork spring tines on 2 & 3!
        t0.add(b + 0.0, 0.9, WOOD_BASS, root, 165)
        t0.chord(b + 1.0, 0.85, CLOCK_SPRING, [tri[0] + 12, tri[2] + 12], 122)
        t0.chord(b + 2.0, 0.85, CLOCK_SPRING, [tri[1] + 12, tri[2] + 12], 108)
        # Winding music-box 8th-note clockwork ripple (Track 1)
        arp = [tri[0] + 12, tri[1] + 12, tri[2] + 12, tri[0] + 24, tri[2] + 12, tri[1] + 12]
        for s, n in enumerate(arp):
            t1.add(b + s * 0.5, 0.42, CLOCK_SPRING, n, 118 if s == 0 else 82)
        # Plucked box string waltz bounce (Track 2)
        t2.add(b + 0.0, 0.8, BOX_BASS, root, 142)
        t2.add(b + 1.0, 0.6, BOX_STRING, tri[1] + 12, 112)
        t2.add(b + 2.0, 0.6, BOX_STRING, tri[2] + 12, 102)
        # Mechanical clockwork tick-tock + waltz hand drum (Track 4)
        t4.add(b + 0.0, 0.42, SAND_DRUM_LOW, 46, 175)
        t4.add(b + 1.0, 0.16, WOOD_CLACK, 69, 138)
        t4.add(b + 2.0, 0.16, WOOD_CLACK, 65, 126)
        # Distant wistful voices (Track 5)
        if bar % 2 == 0:
            t5.chord(b, 2.8, VOICES_FAR, [tri[0] + 12, tri[2] + 12], 82)
        # Urgent tin-soldier march accent (Track 6)
        t6.add(b + 0.0, 1.8, SHELL_HORN, root + 12, 145)
        t6.add(b + 1.5, 0.16, WOOD_CLACK, 74, 130)

    # Poignant, noble, slightly bittersweet waltz melody in 3/4!
    mel = [
        (76, 2.0, 1.02), (72, 1.0, 0.96),
        (71, 2.0, 0.98), (67, 1.0, 0.94),
        (69, 2.0, 1.0), (72, 1.0, 1.02),
        (76, 3.0, 1.06),
        (77, 2.0, 1.06), (74, 1.0, 0.98),
        (76, 2.0, 1.04), (72, 1.0, 0.96),
        (71, 2.0, 1.0), (76, 1.0, 1.04),
        (69, 3.0, 0.98),
        # Second half rises with gallant clockwork pride
        (81, 2.0, 1.08), (77, 1.0, 1.0),
        (79, 2.0, 1.06), (76, 1.0, 0.98),
        (74, 2.0, 1.02), (79, 1.0, 1.06),
        (76, 3.0, 1.04),
        (77, 1.5, 1.06), (74, 0.5, 0.98), (77, 1.0, 1.04),
        (76, 2.0, 1.04), (72, 1.0, 0.96),
        (71, 2.0, 1.02), (68, 1.0, 0.96),
        (69, 3.0, 0.96),
    ]
    t3.melody(0.0, mel, SHELL_HORN, loud=160, flags=NOTE_OPEN_CLIMB)
    return p


def all_pieces():
    return [
        build_mouth(), build_tower(), build_bell(), build_queen(), build_tin_king(),
    ]
