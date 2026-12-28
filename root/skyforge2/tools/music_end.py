"""Ending / Morning music for SKYFORGE 2:
  16 MUSIC_MORNING - calm bright renewal played by ending.c
"""
from music_kit import (
    Piece, NOTE_OPEN_CLIMB,
    GLASS_BOW, WOOD_MARIMBA, WOOD_BASS,
    SHELL_FLUTE, BOX_STRING, VOICES_FAR,
    SAND_DRUM_LOW, SAND_DRUM_MID, GLASS_HARP,
)

D3, E3, Fs3, G3, A3, B3, Cs4 = 50, 52, 54, 55, 57, 59, 61
D4, E4, Fs4, G4, Gs4, A4, B4, Cs5 = 62, 64, 66, 67, 68, 69, 71, 73
D5, E5, Fs5, G5, Gs5, A5, B5, Cs6, D6 = 74, 76, 78, 79, 80, 81, 83, 85, 86


def build_morning():
    """MUSIC_MORNING (16): bright calm morning renewal (102 BPM, 12 bars, D Lydian)."""
    p = Piece(16, "morning", bpm=102, bars=12, on=1 | 2 | 8 | 32, fade=420)
    prog = [
        (D3, [D4, Fs4, A4]), (D3, [D4, E4, A4]), (G3, [D4, G4, B4]), (A3, [E4, A4, Cs5]),
        (B3, [D4, Fs4, B4]), (G3, [D4, G4, B4]), (D3, [D4, Fs4, A4]), (A3, [E4, A4, Cs5]),
        (G3, [D4, G4, B4]), (A3, [E4, A4, Cs5]), (D3, [D4, Fs4, A4]), (D3, [D4, Fs4, A4]),
    ]
    t0, t1, t2, t3, t4, t5, t6 = [p.track(i) for i in range(7)]
    for bar, (root, tri) in enumerate(prog):
        b = bar * 4.0
        t0.add(b, 3.8, WOOD_BASS, root, 145)
        t0.chord(b, 3.9, GLASS_BOW, [tri[0], tri[2]], 72)
        for s in (0, 2, 4, 6):
            t0.add(b + s * 0.5, 0.75, BOX_STRING, tri[s // 2 % 3] + 12, 92 if s % 4 == 0 else 74)
        for s in range(8):
            if s in (0, 2, 3, 5, 6):
                t1.add(b + s * 0.5, 0.42, WOOD_MARIMBA, tri[s % 3] + 12, 86 if s % 3 == 0 else 66)
        t2.add(b + 0.0, 0.8, BOX_STRING, tri[0] + 12, 102)
        t2.add(b + 2.0, 0.8, BOX_STRING, tri[2] + 12, 94)
        t4.add(b + 0.0, 0.42, SAND_DRUM_LOW, 48, 138)
        t4.add(b + 2.0, 0.36, SAND_DRUM_MID, 60, 122)
        if bar % 2 == 0:
            t5.chord(b, 3.8, VOICES_FAR, [tri[0] + 12, tri[2] + 12], 84)
            t5.add(b, 2.8, GLASS_HARP, tri[2] + 12, 94)

    mel = [
        (D5, 1.5, 0.96), (A5, 1.5, 1.04), (Fs5, 1.0, 0.96),
        (E5, 2.0, 0.94), (A5, 2.0, 1.0),
        (B5, 1.5, 1.04), (A5, 0.5, 0.96), (G5, 2.0, 0.96),
        (E5, 3.0, 0.94), (None, 1.0, 0),
        (Fs5, 1.5, 0.98), (B5, 1.5, 1.04), (A5, 1.0, 0.98),
        (G5, 2.0, 0.98), (D5, 2.0, 0.94),
        (Fs5, 1.5, 0.98), (A5, 2.5, 1.02),
        (E5, 3.0, 0.94), (None, 1.0, 0),
        (G5, 1.5, 0.98), (B5, 1.5, 1.04), (A5, 1.0, 0.98),
        (E5, 1.5, 0.96), (Fs5, 0.5, 0.96), (A5, 2.0, 1.02),
        (Fs5, 1.5, 0.98), (E5, 0.5, 0.94), (D5, 2.0, 0.96),
        (D5, 3.5, 0.90), (None, 0.5, 0),
    ]
    t3.melody(0.0, mel, SHELL_FLUTE, loud=146, flags=NOTE_OPEN_CLIMB)
    return p


def all_pieces():
    return [build_morning()]
