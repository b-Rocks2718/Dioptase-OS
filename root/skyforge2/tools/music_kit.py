"""Shared music builder, modal scale helpers, clash checker, and binary packer
for SKYFORGE 2 (data/music.dat). Matches mix.h bit-for-bit."""
import os
import struct

MAGIC = 0x3246534D                   # "MSF2"
PIECES = 30
TRACKS = 7
VILLAGES = 8
NOTE_MAX = 65536
BLOCK_MS = 4.0

# Instrument indices matching mix.h
GLASS_BOW = 0
GLASS_STRUCK = 1
WOOD_MARIMBA = 2
WOOD_BASS = 3
SHELL_HORN = 4
SHELL_FLUTE = 5
BOX_STRING = 6
BOX_BASS = 7
VOICES_FAR = 8
VOICES_VILLAGE = 9
SAND_DRUM_LOW = 10
SAND_DRUM_MID = 11
WOOD_CLACK = 12
SAND_SHAKER = 13
GLASS_HARP = 14
CLOCK_SPRING = 15
BRASS = 16
SNARE = 17

DRUM_INSTS = {SAND_DRUM_LOW, SAND_DRUM_MID, WOOD_CLACK, SAND_SHAKER, SNARE}

NOTE_OPEN_CLIMB = 1


def beat_ms(bpm):
    """Duration of one quarter-note beat in milliseconds."""
    return 60000.0 / float(bpm)


class Track:
    """One looping or one-shot synced musical layer."""

    def __init__(self, bars, bpm, beats_per_bar=4, again=0):
        self.bpm = bpm
        self.beats_per_bar = beats_per_bar
        self.bms = beat_ms(bpm)
        self.ms = bars * beats_per_bar * self.bms
        self.again = -1 if again < 0 else again * beats_per_bar * self.bms
        self.notes = []

    def add(self, beat, dur_beats, inst, pitch, loud=160, shift=0, bend=0, flags=0):
        """Append one note event timed in beats from track start."""
        if pitch is None or loud <= 0:
            return
        at = max(0, int(round(beat * self.bms / BLOCK_MS)))
        dur = max(1, min(65535, int(round(dur_beats * self.bms / BLOCK_MS))))
        p = max(12, min(115, int(pitch)))
        v = max(1, min(255, int(loud)))
        sh = max(0, min(255, int(shift) + 128))
        bd = max(0, min(255, int(bend) + 128))
        fl = int(flags) & 255
        self.notes.append((at, dur, inst, p, v, sh, bd, fl))

    def chord(self, beat, dur_beats, inst, pitches, loud=120, flags=0):
        """Add a sustained chord with gentle stagger for acoustic warmth."""
        for i, p in enumerate(pitches):
            self.add(beat + i * 0.02, dur_beats - i * 0.02, inst, p, loud, flags=flags)

    def melody(self, start_beat, seq, inst, loud=170, flags=0):
        """Add a list of (pitch_or_None, dur_beats[, loud_mul]) tuples."""
        b = float(start_beat)
        for item in seq:
            if len(item) == 2:
                p, d = item
                lm = 1.0
            else:
                p, d, lm = item
            if p is not None:
                self.add(b, max(0.08, d * 0.92), inst, p, int(loud * lm), flags=flags)
            b += d
        return b


class Piece:
    """One multi-layer music piece matching struct Piece in mix.h."""

    def __init__(self, number, name, bpm, bars, beats_per_bar=4, on=1, fade=400, lead=0, again=0):
        self.number = number
        self.name = name
        self.bpm = bpm
        self.bars = bars
        self.beats_per_bar = beats_per_bar
        self.on = on
        self.fade = fade
        self.lead = lead
        self.tracks = [Track(bars, bpm, beats_per_bar, again=again) for _ in range(TRACKS)]

    def track(self, idx):
        return self.tracks[idx]


def check_clashes(pieces, villages):
    """Detect harsh simultaneous minor-second (1 semitone) clashes across layers."""
    clashes = []
    for pid, p in sorted(pieces.items()):
        # Sample every eighth-note grid point
        step = max(1, int(round(0.5 * beat_ms(p.bpm) / BLOCK_MS)))
        total = max((int(round(t.ms / BLOCK_MS)) for t in p.tracks), default=0)
        for t in range(0, total, step):
            active = []
            for k, tr in enumerate(p.tracks):
                for n in tr.notes:
                    if n[2] in DRUM_INSTS:
                        continue
                    if n[0] <= t < n[0] + n[1]:
                        active.append((k, n[3] % 12, n[3]))
            pcs = {pc for _, pc, _ in active}
            for pc in pcs:
                if (pc + 1) % 12 in pcs:
                    # Only flag if they are in the same octave or close (<14 semitones)
                    close = [
                        (a, b) for a in active for b in active
                        if a[0] < b[0] and abs(a[2] - b[2]) in (1, 13)
                    ]
                    if close:
                        clashes.append((p.name, t, close[0]))
                        break
            if len([c for c in clashes if c[0] == p.name]) >= 5:
                break
    return clashes


def pack_music_dat(out_path, pieces, villages):
    """Serialize all pieces and eight 4-bar village songs into data/music.dat."""
    all_notes = []
    piece_headers = []

    for pid in range(PIECES):
        p = pieces.get(pid)
        if not p:
            piece_headers.append(struct.pack("<5i", 0, 0, 0, 0, 120) + b"\x00" * (16 * TRACKS))
            continue
        hdr = struct.pack("<5i", p.on, p.fade, len(p.tracks), p.lead, p.bpm)
        t_bytes = []
        for k in range(TRACKS):
            if k < len(p.tracks):
                tr = p.tracks[k]
                tr.notes.sort(key=lambda x: x[0])
                first = len(all_notes)
                all_notes.extend(tr.notes)
                blocks = max(1, int(round(tr.ms / BLOCK_MS)))
                again = -1 if tr.again < 0 else int(round(tr.again / BLOCK_MS))
                t_bytes.append(struct.pack("<4i", first, len(tr.notes), blocks, again))
            else:
                t_bytes.append(struct.pack("<4i", 0, 0, 0, 0))
        piece_headers.append(hdr + b"".join(t_bytes))

    village_headers = []
    for vid in range(VILLAGES):
        tr = villages.get(vid)
        if not tr:
            village_headers.append(struct.pack("<4i", 0, 0, 0, 0))
            continue
        tr.notes.sort(key=lambda x: x[0])
        first = len(all_notes)
        all_notes.extend(tr.notes)
        blocks = max(1, int(round(tr.ms / BLOCK_MS)))
        again = -1 if tr.again < 0 else int(round(tr.again / BLOCK_MS))
        village_headers.append(struct.pack("<4i", first, len(tr.notes), blocks, again))

    if len(all_notes) > NOTE_MAX:
        raise ValueError("Too many notes: %d > %d" % (len(all_notes), NOTE_MAX))

    note_bytes = b"".join(struct.pack("<iH6B", *x) for x in all_notes)
    os.makedirs(os.path.dirname(out_path), exist_ok=True)
    with open(out_path, "wb") as f:
        f.write(struct.pack("<2i", MAGIC, len(all_notes)))
        for h in piece_headers:
            f.write(h)
        for vh in village_headers:
            f.write(vh)
        f.write(note_bytes)

    size = os.path.getsize(out_path)
    print("music.dat: %d pieces, %d villages, %d notes, %d bytes" % (
        len(pieces), len(villages), len(all_notes), size))
