#!/usr/bin/env python3
"""
OVERDRIVE FM Radio soundtrack & fanfare composer.

Produces rich multi-channel arcade synthwave / OutRun / Ridge Racer tracks
compiled into compact pattern/order tables for the 25 kHz sample tracker.

Channels (6 music voices):
  0: Lead (FM Brass / Guitar Lead / Bright Synth)
  1: Harmony / Counter-lead / Pluck
  2: Arpeggio / Chord Stab
  3: Slap / Synth Bass
  4: Kick / Tom (pitched percussion)
  5: Snare / Hi-Hat / Crash
"""

# Instrument IDs (must match gen_assets.py)
INST_BRASS = 0       # Bright Sega FM brass lead
INST_SYNTH_LEAD = 1  # Punchy resonant synth lead
INST_GUITAR = 2      # Overdriven arcade rock guitar
INST_PLUCK = 3       # Crisp synthwave arpeggio pluck
INST_PAD = 4         # Warm detuned supersaw pad
INST_SLAP_BASS = 5   # Funky OutRun slap bass
INST_SYNTH_BASS = 6  # Driving octave synthwave bass
INST_BELL = 7        # Shimmering FM crystal bell
INST_KICK = 8        # Punchy 80s analog kick
INST_SNARE = 9       # Gated 80s snare
INST_HIHAT = 10      # Crisp closed hi-hat
INST_OHAT = 11       # Open hi-hat
INST_CRASH = 12      # Bright crash cymbal
INST_TOM = 13        # Synth tom

NOTE_MAP = {
    'C': 0, 'C#': 1, 'Db': 1, 'D': 2, 'D#': 3, 'Eb': 3,
    'E': 4, 'F': 5, 'F#': 6, 'Gb': 6, 'G': 7, 'G#': 8,
    'Ab': 8, 'A': 9, 'A#': 10, 'Bb': 10, 'B': 11,
}

def n(name):
    """Convert note name like 'C4', 'F#5', 'Bb2' to MIDI note number."""
    if name is None or name == '.' or name == '-':
        return 0
    if name == 'OFF':
        return 255
    i = 1
    if len(name) > 1 and name[1] in ('#', 'b'):
        i = 2
    pitch = NOTE_MAP[name[:i]]
    octave = int(name[i:])
    return (octave + 1) * 12 + pitch

def chord_notes(root, quality):
    r = n(root)
    intervals = {
        'maj': (0, 4, 7),
        'min': (0, 3, 7),
        'maj7': (0, 4, 7, 11),
        'min7': (0, 3, 7, 10),
        'dom7': (0, 4, 7, 10),
        'sus4': (0, 5, 7),
        'add9': (0, 4, 7, 14),
        'm9': (0, 3, 7, 14),
        '5': (0, 7, 12),
    }[quality]
    return [r + iv for iv in intervals]

def empty_pat(steps=16):
    # Each row: list of 6 (note, inst, vol) tuples; note=0 means sustain/empty, 255=cut
    return [[(0, 0, 0) for _ in range(6)] for _ in range(steps)]

def set_mel(pat, ch, inst, vol, notes_str):
    tokens = notes_str.split()
    for i, tok in enumerate(tokens[:len(pat)]):
        if tok == '.':
            continue
        elif tok == '-':
            pat[i][ch] = (255, 0, 0)
        else:
            pat[i][ch] = (n(tok), inst, vol)

def add_arp(pat, ch, inst, vol, chord, pattern=(0, 1, 2, 1)):
    m = len(chord)
    for i in range(len(pat)):
        idx = pattern[i % len(pattern)]
        oct_add = 12 if idx >= m else 0
        note = chord[idx % m] + oct_add
        v = vol if (i % 4 == 0) else int(vol * 0.78)
        pat[i][ch] = (note, inst, v)

def add_bass_octave(pat, ch, inst, vol, root_note, groove='driving'):
    r = n(root_note)
    if groove == 'driving':
        for i in range(len(pat)):
            note = r if (i % 2 == 0) else r + 12
            v = vol if (i % 4 == 0) else int(vol * 0.82)
            pat[i][ch] = (note, inst, v)
    elif groove == 'funk':
        # OutRun slap bass groove
        hits = {0: (0, 1.0), 2: (12, 0.75), 3: (0, 0.85), 6: (7, 0.8),
                8: (0, 0.95), 10: (10, 0.78), 11: (12, 0.88), 14: (7, 0.82), 15: (10, 0.72)}
        for i, (semi, sc) in hits.items():
            if i < len(pat):
                pat[i][ch] = (r + semi, inst, int(vol * sc))
    elif groove == 'euro':
        # Fast octave offbeat eurobeat bass
        for i in range(len(pat)):
            if i % 2 == 0:
                pat[i][ch] = (r, inst, int(vol * 0.88))
            else:
                pat[i][ch] = (r + 12, inst, vol)
    elif groove == 'rock':
        # Driving 8th-note rock bass with syncopation
        hits = [0, 2, 4, 6, 8, 10, 11, 12, 14]
        for i in hits:
            if i < len(pat):
                semi = 12 if i in (6, 11) else (7 if i == 14 else 0)
                pat[i][ch] = (r + semi, inst, vol if i % 4 == 0 else int(vol * 0.8))

def add_drums(pat, style='outrun', fill=False, crash=False):
    for i in range(len(pat)):
        # Ch 4: Kick / Tom
        if style == 'outrun':
            if i in (0, 4, 8, 12):
                pat[i][4] = (36, INST_KICK, 56)
            elif i == 14:
                pat[i][4] = (36, INST_KICK, 40)
            # Ch 5: Snare / Hats
            if i in (4, 12):
                pat[i][5] = (48, INST_SNARE, 54)
            elif i in (2, 6, 10, 14):
                pat[i][5] = (60, INST_OHAT, 34)
            else:
                pat[i][5] = (60, INST_HIHAT, 28)
        elif style == 'synthwave':
            if i in (0, 6, 8, 10):
                pat[i][4] = (36, INST_KICK, 58)
            if i in (4, 12):
                pat[i][5] = (48, INST_SNARE, 58)
            elif i % 2 == 0:
                pat[i][5] = (60, INST_HIHAT, 30)
            else:
                pat[i][5] = (60, INST_HIHAT, 20)
        elif style == 'eurobeat':
            if i in (0, 4, 8, 12):
                pat[i][4] = (36, INST_KICK, 60)
            if i in (4, 12):
                pat[i][5] = (48, INST_SNARE, 54)
            elif i in (2, 6, 10, 14):
                pat[i][5] = (60, INST_OHAT, 38)
            else:
                pat[i][5] = (60, INST_HIHAT, 26)
        elif style == 'rock':
            if i in (0, 3, 8, 10):
                pat[i][4] = (36, INST_KICK, 58)
            if i in (4, 12):
                pat[i][5] = (48, INST_SNARE, 58)
            elif i % 2 == 0:
                pat[i][5] = (60, INST_HIHAT, 32)
        elif style == 'trance':
            if i in (0, 4, 8, 12):
                pat[i][4] = (36, INST_KICK, 60)
            if i in (2, 6, 10, 14):
                pat[i][5] = (60, INST_OHAT, 36)
            elif i in (4, 12):
                pat[i][5] = (48, INST_SNARE, 48)
            else:
                pat[i][5] = (60, INST_HIHAT, 24)
    if crash:
        pat[0][5] = (60, INST_CRASH, 46)
    if fill:
        pat[12][4] = (52, INST_TOM, 50)
        pat[13][4] = (49, INST_TOM, 50)
        pat[14][4] = (45, INST_TOM, 52)
        pat[15][4] = (41, INST_TOM, 54)
        pat[14][5] = (48, INST_SNARE, 48)
        pat[15][5] = (48, INST_SNARE, 56)


def build_song_emerald_sunset():
    """FM 104.5 - EMERALD SUNSET (OutRun sunny synth-funk in F major, 130 BPM)"""
    pats = []
    # Progression: Fmaj7 -> Dm7 -> Bbmaj7 -> C7 (bright coastal magic!)
    prog_a = [('F3', 'maj7', 'F2'), ('D3', 'min7', 'D2'), ('Bb2', 'maj7', 'Bb1'), ('C3', 'dom7', 'C2')]
    mel_a = [
        "A4 . C5 . F5 . E5 . D5 . C5 . A4 . G4 .",
        "A4 . . . F4 . A4 . C5 . D5 . C5 . A4 .",
        "D5 . F5 . A5 . G5 . F5 . D5 . C5 . Bb4 .",
        "C5 . E5 . G5 . F5 . E5 . D5 . C5 . . .",
    ]
    mel_b = [
        "F5 . A5 . G5 . F5 . E5 . C5 . A4 . C5 .",
        "D5 . F5 . E5 . D5 . C5 . A4 . F4 . A4 .",
        "Bb4 . D5 . F5 . A5 . G5 . F5 . D5 . F5 .",
        "G5 . . . E5 . C5 . D5 . E5 . G5 . . .",
    ]
    # Bridge: Gm7 -> Am7 -> Bbmaj7 -> Csus4/C7
    prog_c = [('G3', 'min7', 'G2'), ('A3', 'min7', 'A2'), ('Bb2', 'maj7', 'Bb1'), ('C3', 'sus4', 'C2')]
    mel_c = [
        "Bb4 . D5 . F5 . . . D5 . Bb4 . G4 . Bb4 .",
        "C5 . E5 . G5 . . . E5 . C5 . A4 . C5 .",
        "D5 . F5 . A5 . . . G5 . F5 . D5 . C5 .",
        "G5 . F5 . E5 . D5 . C5 . G4 . A4 . C5 .",
    ]
    # Intro groove (2 bars without lead)
    for k in range(2):
        p = empty_pat()
        rt, q, br = prog_a[k]
        add_arp(p, 2, INST_PLUCK, 34, chord_notes(rt, q), (0, 1, 2, 3, 2, 1, 0, 2))
        add_bass_octave(p, 3, INST_SLAP_BASS, 50, br, 'funk')
        add_drums(p, 'outrun', fill=(k == 1), crash=(k == 0))
        pats.append(p)
    # Section A (4 bars)
    for k in range(4):
        p = empty_pat()
        rt, q, br = prog_a[k]
        set_mel(p, 0, INST_BRASS, 50, mel_a[k])
        p[0][1] = (n(rt) + 12, INST_PAD, 28)
        add_arp(p, 2, INST_PLUCK, 32, chord_notes(rt, q), (0, 2, 1, 3))
        add_bass_octave(p, 3, INST_SLAP_BASS, 52, br, 'funk')
        add_drums(p, 'outrun', fill=(k == 3), crash=(k == 0))
        pats.append(p)
    # Section B (4 bars, higher octave excitement)
    for k in range(4):
        p = empty_pat()
        rt, q, br = prog_a[k]
        set_mel(p, 0, INST_BRASS, 54, mel_b[k])
        p[0][1] = (n(rt) + 16 if q == 'maj7' else n(rt) + 15, INST_BELL, 30)
        add_arp(p, 2, INST_PLUCK, 34, chord_notes(rt, q), (0, 1, 2, 3, 4, 3, 2, 1))
        add_bass_octave(p, 3, INST_SLAP_BASS, 52, br, 'funk')
        add_drums(p, 'outrun', fill=(k == 3), crash=(k == 0))
        pats.append(p)
    # Section C (Bridge, 4 bars)
    for k in range(4):
        p = empty_pat()
        rt, q, br = prog_c[k]
        set_mel(p, 0, INST_SYNTH_LEAD, 52, mel_c[k])
        p[0][1] = (n(rt) + 12, INST_PAD, 30)
        add_arp(p, 2, INST_BELL, 30, chord_notes(rt, q), (0, 2, 1, 3))
        add_bass_octave(p, 3, INST_SLAP_BASS, 50, br, 'funk')
        add_drums(p, 'outrun', fill=(k == 3), crash=(k == 0))
        pats.append(p)

    order = [0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 6, 7, 8, 9]
    return {'name': 'EMERALD SUNSET', 'bpm': 130, 'loop': 2, 'pats': pats, 'order': order}


def build_song_neon_expressway():
    """FM 107.9 - NEON EXPRESSWAY (Driving midnight synthwave in A minor, 138 BPM)"""
    pats = []
    prog = [('A2', 'min', 'A1'), ('F2', 'maj', 'F1'), ('C3', 'maj', 'C2'), ('G2', 'maj', 'G1')]
    prog2 = [('D3', 'min', 'D2'), ('F2', 'maj', 'F1'), ('G2', 'maj', 'G1'), ('E2', 'maj', 'E1')]
    mel_a = [
        "A4 . . . C5 . E5 . A5 . G5 . E5 . C5 .",
        "F5 . . . E5 . C5 . A4 . . . C5 . D5 .",
        "E5 . . . G5 . C6 . B5 . G5 . E5 . C5 .",
        "D5 . . . B4 . G4 . A4 . B4 . G4 . . .",
    ]
    mel_b = [
        "E5 . E5 . A5 . G5 . E5 . D5 . C5 . A4 .",
        "C5 . C5 . F5 . E5 . C5 . A4 . G4 . A4 .",
        "G5 . G5 . E5 . C5 . G5 . A5 . G5 . E5 .",
        "D5 . E5 . G5 . B5 . A5 . G5 . E5 . D5 .",
    ]
    mel_c = [
        "F5 . . . A5 . G5 . F5 . E5 . D5 . A4 .",
        "A5 . . . G5 . F5 . E5 . C5 . A4 . C5 .",
        "B5 . . . A5 . G5 . D5 . G5 . B5 . A5 .",
        "G#5 . . . E5 . B4 . E5 . G#5 . B5 . . .",
    ]
    for k in range(4):
        p = empty_pat()
        rt, q, br = prog[k]
        set_mel(p, 0, INST_SYNTH_LEAD, 52, mel_a[k])
        p[0][1] = (n(rt) + 12, INST_PAD, 32)
        add_arp(p, 2, INST_PLUCK, 36, chord_notes(rt, q), (0, 1, 2, 3, 2, 1, 0, 2))
        add_bass_octave(p, 3, INST_SYNTH_BASS, 54, br, 'driving')
        add_drums(p, 'synthwave', fill=(k == 3), crash=(k == 0))
        pats.append(p)
    for k in range(4):
        p = empty_pat()
        rt, q, br = prog[k]
        set_mel(p, 0, INST_BRASS, 54, mel_b[k])
        p[0][1] = (n(rt) + 19, INST_PAD, 28)
        add_arp(p, 2, INST_PLUCK, 36, chord_notes(rt, q), (0, 2, 1, 3, 2, 0, 1, 2))
        add_bass_octave(p, 3, INST_SYNTH_BASS, 54, br, 'driving')
        add_drums(p, 'synthwave', fill=(k == 3), crash=(k == 0))
        pats.append(p)
    for k in range(4):
        p = empty_pat()
        rt, q, br = prog2[k]
        set_mel(p, 0, INST_GUITAR, 52, mel_c[k])
        p[0][1] = (n(rt) + 12, INST_PAD, 30)
        add_arp(p, 2, INST_BELL, 32, chord_notes(rt, q), (0, 1, 2, 1))
        add_bass_octave(p, 3, INST_SYNTH_BASS, 54, br, 'driving')
        add_drums(p, 'synthwave', fill=(k == 3), crash=(k == 0))
        pats.append(p)
    order = [0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 4, 5, 6, 7]
    return {'name': 'NEON EXPRESSWAY', 'bpm': 138, 'loop': 0, 'pats': pats, 'order': order}


def build_song_canyon_runner():
    """FM 98.3 - CANYON RUNNER (Sun-baked arcade rock-synth in E minor / G major, 134 BPM)"""
    pats = []
    prog = [('E2', '5', 'E1'), ('C3', '5', 'C2'), ('D3', '5', 'D2'), ('E2', '5', 'E1')]
    prog2 = [('G2', 'maj', 'G1'), ('D3', 'maj', 'D2'), ('C3', 'maj', 'C2'), ('B2', '5', 'B1')]
    mel_a = [
        "E5 . . . G5 . A5 . B5 . A5 . G5 . E5 .",
        "C5 . E5 . G5 . . . A5 . G5 . E5 . C5 .",
        "D5 . F#5 . A5 . . . B5 . A5 . F#5 . D5 .",
        "E5 . G5 . B5 . E6 . D6 . B5 . A5 . G5 .",
    ]
    mel_b = [
        "B5 . . . G5 . D5 . G5 . A5 . B5 . D6 .",
        "A5 . . . F#5 . D5 . F#5 . A5 . D6 . C6 .",
        "G5 . . . E5 . C5 . E5 . G5 . C6 . B5 .",
        "B5 . A5 . G5 . F#5 . E5 . F#5 . G5 . B5 .",
    ]
    for k in range(4):
        p = empty_pat()
        rt, q, br = prog[k]
        set_mel(p, 0, INST_GUITAR, 54, mel_a[k])
        p[0][1] = (n(rt) + 12, INST_BRASS, 32)
        p[8][1] = (n(rt) + 19, INST_BRASS, 28)
        add_arp(p, 2, INST_PLUCK, 30, chord_notes(rt, q), (0, 1, 2, 1))
        add_bass_octave(p, 3, INST_SLAP_BASS, 52, br, 'rock')
        add_drums(p, 'rock', fill=(k == 3), crash=(k == 0))
        pats.append(p)
    for k in range(4):
        p = empty_pat()
        rt, q, br = prog2[k]
        set_mel(p, 0, INST_GUITAR, 54, mel_b[k])
        p[0][1] = (n(rt) + 12, INST_PAD, 30)
        add_arp(p, 2, INST_PLUCK, 32, chord_notes(rt, q), (0, 1, 2, 1))
        add_bass_octave(p, 3, INST_SLAP_BASS, 52, br, 'rock')
        add_drums(p, 'rock', fill=(k == 3), crash=(k == 0))
        pats.append(p)
    order = [0, 1, 2, 3, 0, 1, 2, 3, 4, 5, 6, 7, 4, 5, 6, 7]
    return {'name': 'CANYON RUNNER', 'bpm': 134, 'loop': 0, 'pats': pats, 'order': order}


def build_song_midnight_apex():
    """FM 101.1 - MIDNIGHT APEX (High-octane Eurobeat Drift Rush in D minor, 148 BPM)"""
    pats = []
    prog = [('D3', 'min', 'D2'), ('Bb2', 'maj', 'Bb1'), ('C3', 'maj', 'C2'), ('A2', 'maj', 'A1')]
    prog2 = [('G2', 'min', 'G1'), ('A2', 'min', 'A1'), ('Bb2', 'maj', 'Bb1'), ('C3', 'maj', 'C2')]
    mel_a = [
        "D5 . F5 . A5 . D6 . C6 . A5 . F5 . A5 .",
        "Bb5 . . . A5 . F5 . D5 . F5 . Bb5 . A5 .",
        "C6 . . . G5 . E5 . C5 . E5 . G5 . C6 .",
        "A5 . G5 . E5 . C#5 . A4 . C#5 . E5 . A5 .",
    ]
    mel_b = [
        "A5 . A5 . G5 . F5 . G5 . A5 . D6 . . .",
        "Bb5 . Bb5 . A5 . G5 . F5 . G5 . Bb5 . . .",
        "C6 . C6 . B5 . A5 . G5 . A5 . C6 . . .",
        "C#6 . . . A5 . E5 . A5 . B5 . C#6 . . .",
    ]
    mel_c = [
        "G5 . Bb5 . D6 . . . Bb5 . G5 . D5 . G5 .",
        "A5 . C6 . E6 . . . C6 . A5 . E5 . A5 .",
        "Bb5 . D6 . F6 . . . D6 . Bb5 . F5 . Bb5 .",
        "C6 . G5 . E5 . C5 . G5 . A5 . B5 . C6 .",
    ]
    for k in range(4):
        p = empty_pat()
        rt, q, br = prog[k]
        set_mel(p, 0, INST_BRASS, 56, mel_a[k])
        add_arp(p, 2, INST_SYNTH_LEAD, 34, chord_notes(rt, q), (0, 2, 1, 2, 3, 2, 1, 2))
        add_bass_octave(p, 3, INST_SYNTH_BASS, 56, br, 'euro')
        add_drums(p, 'eurobeat', fill=(k == 3), crash=(k == 0))
        pats.append(p)
    for k in range(4):
        p = empty_pat()
        rt, q, br = prog[k]
        set_mel(p, 0, INST_SYNTH_LEAD, 56, mel_b[k])
        p[0][1] = (n(rt) + 12, INST_BRASS, 34)
        p[6][1] = (n(rt) + 12, INST_BRASS, 30)
        add_arp(p, 2, INST_PLUCK, 36, chord_notes(rt, q), (0, 1, 2, 3))
        add_bass_octave(p, 3, INST_SYNTH_BASS, 56, br, 'euro')
        add_drums(p, 'eurobeat', fill=(k == 3), crash=(k == 0))
        pats.append(p)
    for k in range(4):
        p = empty_pat()
        rt, q, br = prog2[k]
        set_mel(p, 0, INST_BRASS, 54, mel_c[k])
        p[0][1] = (n(rt) + 12, INST_PAD, 30)
        add_arp(p, 2, INST_BELL, 34, chord_notes(rt, q), (0, 1, 2, 1))
        add_bass_octave(p, 3, INST_SYNTH_BASS, 54, br, 'euro')
        add_drums(p, 'eurobeat', fill=(k == 3), crash=(k == 0))
        pats.append(p)
    order = [0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 4, 5, 6, 7]
    return {'name': 'MIDNIGHT APEX', 'bpm': 148, 'loop': 0, 'pats': pats, 'order': order}


def build_song_starlight_overdrive():
    """FM 109.7 - STARLIGHT OVERDRIVE (Euphoric hyperspeed trance in C minor / Eb major, 152 BPM)"""
    pats = []
    prog = [('C3', 'min', 'C2'), ('Ab2', 'maj', 'Ab1'), ('Eb3', 'maj', 'Eb2'), ('Bb2', 'maj', 'Bb1')]
    mel_a = [
        "G5 . C6 . D6 . Eb6 . D6 . C6 . G5 . C6 .",
        "Ab5 . C6 . Eb6 . . . D6 . C6 . Ab5 . C6 .",
        "Bb5 . Eb6 . F6 . G6 . F6 . Eb6 . Bb5 . Eb6 .",
        "F6 . . . D6 . Bb5 . F5 . Bb5 . D6 . F6 .",
    ]
    mel_b = [
        "C6 . . . G5 . Eb5 . G5 . C6 . Eb6 . D6 .",
        "C6 . . . Ab5 . Eb5 . Ab5 . C6 . Eb6 . F6 .",
        "G6 . . . Eb6 . Bb5 . Eb6 . G6 . F6 . Eb6 .",
        "D6 . . . Bb5 . F5 . Bb5 . D6 . F6 . G6 .",
    ]
    for k in range(4):
        p = empty_pat()
        rt, q, br = prog[k]
        set_mel(p, 0, INST_SYNTH_LEAD, 54, mel_a[k])
        p[0][1] = (n(rt) + 12, INST_PAD, 34)
        add_arp(p, 2, INST_BELL, 38, chord_notes(rt, q), (0, 1, 2, 3, 4, 3, 2, 1))
        add_bass_octave(p, 3, INST_SYNTH_BASS, 56, br, 'driving')
        add_drums(p, 'trance', fill=(k == 3), crash=(k == 0))
        pats.append(p)
    for k in range(4):
        p = empty_pat()
        rt, q, br = prog[k]
        set_mel(p, 0, INST_BRASS, 56, mel_b[k])
        p[0][1] = (n(rt) + 19, INST_PAD, 32)
        add_arp(p, 2, INST_PLUCK, 38, chord_notes(rt, q), (0, 2, 1, 3, 2, 4, 3, 1))
        add_bass_octave(p, 3, INST_SYNTH_BASS, 56, br, 'driving')
        add_drums(p, 'trance', fill=(k == 3), crash=(k == 0))
        pats.append(p)
    order = [0, 1, 2, 3, 4, 5, 6, 7]
    return {'name': 'STARLIGHT OVERDRIVE', 'bpm': 152, 'loop': 0, 'pats': pats, 'order': order}


def build_song_victory():
    """Triumphant Podium Victory Anthem in C major, 136 BPM."""
    pats = []
    prog = [('C3', 'maj', 'C2'), ('G2', 'maj', 'G1'), ('A2', 'min', 'A1'), ('F2', 'maj', 'F1')]
    mel = [
        "C5 . E5 . G5 . C6 . . . B5 . G5 . C6 .",
        "D6 . . . B5 . G5 . D5 . G5 . B5 . D6 .",
        "E6 . . . C6 . A5 . E5 . A5 . C6 . E6 .",
        "F6 . E6 . D6 . C6 . B5 . A5 . G5 . . .",
    ]
    for k in range(4):
        p = empty_pat()
        rt, q, br = prog[k]
        set_mel(p, 0, INST_BRASS, 56, mel[k])
        p[0][1] = (n(rt) + 12, INST_PAD, 34)
        add_arp(p, 2, INST_BELL, 34, chord_notes(rt, q), (0, 1, 2, 3))
        add_bass_octave(p, 3, INST_SLAP_BASS, 52, br, 'funk')
        add_drums(p, 'outrun', fill=(k == 3), crash=(k == 0))
        pats.append(p)
    return {'name': 'PODIUM VICTORY', 'bpm': 136, 'loop': 0, 'pats': pats, 'order': [0, 1, 2, 3]}


def all_songs():
    return [
        build_song_emerald_sunset(),
        build_song_neon_expressway(),
        build_song_canyon_runner(),
        build_song_midnight_apex(),
        build_song_starlight_overdrive(),
        build_song_victory(),
    ]
