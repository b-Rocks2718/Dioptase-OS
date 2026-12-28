"""Shared constants, note builders, and track classes for OVERDRIVE 2 music."""

MAGIC = 0x32564F4D  # "MOV2"
PIECES = 32
TRACKS = 6
NOTE_MAX = 65536
BLOCK_MS = 4.0      # 4 ms per block (250 blocks/s)

# Instrument IDs matching mix.h
ANALOG_BASS = 0
SUB_BASS = 1
WARM_PAD = 2
RHODES = 3
NYLON = 4
SYNTH_LEAD = 5
ARP_PLUCK = 6
BRASS_LEAD = 7
CHOIR_OSC = 8
GLASS_BELL = 9
KICK = 10
SNARE = 11
HAT = 12
RIM_CLAVE = 13
ACID_BASS = 14
ORGAN_SURF = 15

# Note flags matching mix.h
NOTE_FILTER_OPEN = 1
NOTE_OCTAVE_OD = 2


class Track:
    """One synced layer of a piece, timed in beats (at piece BPM) or milliseconds."""

    def __init__(self, beats, bpm=120, again_beats=0):
        self.bpm = bpm
        self.beat_ms = 60000.0 / bpm
        self.ms = beats * self.beat_ms
        self.again = -1 if again_beats < 0 else again_beats * self.beat_ms
        self.notes = []

    def add(self, beat, dur_beats, inst, pitch, loud=160, shift=0, bend=0, flags=0):
        """Add one note event at `beat` lasting `dur_beats`."""
        at = max(0, int(round(beat * self.beat_ms / BLOCK_MS)))
        dur = max(1, min(65000, int(round(dur_beats * self.beat_ms / BLOCK_MS))))
        sh = max(0, min(255, int(round(shift * 64)) + 128))
        bn = max(0, min(255, int(round(bend)) + 128))
        ld = max(1, min(255, int(round(loud))))
        pt = max(12, min(115, int(pitch)))
        self.notes.append((at, dur, inst, pt, ld, sh, bn, flags))

    def chord(self, beat, dur_beats, inst, pitches, loud=120, spread=0.0, flags=0):
        """Add a simultaneous or gently rolled chord."""
        for i, p in enumerate(pitches):
            self.add(beat + i * spread, max(0.1, dur_beats - i * spread), inst, p, loud, flags=flags)


class Piece:
    """One multi-layer music piece locked to 120 BPM (or an even division)."""

    def __init__(self, number, tracks, on=1, fade=400, lead=0, bpm=120):
        self.number = number
        self.tracks = tracks
        self.on = on
        self.fade = fade
        self.lead = lead
        self.bpm = bpm


def n(name):
    """Convert pitch name like 'C4', 'F#3', 'Bb5' to MIDI note number."""
    base = {"C": 0, "D": 2, "E": 4, "F": 5, "G": 7, "A": 9, "B": 11}[name[0].upper()]
    i = 1
    if i < len(name) and name[i] in "#b":
        base += 1 if name[i] == "#" else -1
        i += 1
    octv = int(name[i:])
    return (octv + 1) * 12 + base
