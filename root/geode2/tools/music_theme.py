"""Core musical DNA and score-building primitives for GEODE 2.

Defines the eight people's notes and instruments, the F#m11 / Dmaj13 harmonic
palette, voice-leading helpers, and Track/Piece/Moment builders shared by
music_moments.py, music_worlds.py, music_creatures.py, and gen_music.py.
"""
import random

MAGIC = 0x3247554D                   # "MUG2"
PIECES = 40
MOMENTS = 20
TRACKS = 9
NOTE_MAX = 65536
BLOCK_MS = 4.0

# Instruments matching score.h (0..7 are the eight people).
(REED, GLASS, WHISTLE, BOX, HUM, BRONZE, PLUCK, BOW,
 SUB_PAD, CHOIR_PAD, FELT, MARIMBA, CHIME, WATER_HARP, BRASS_GEAR, WIND_FLUTE) = range(16)

# Music piece IDs matching audio.h.
(MUSIC_TITLE, MUSIC_ISLAND, MUSIC_UNDERWOOD, MUSIC_STILL_SEA, MUSIC_DRIFT,
 MUSIC_WORKS, MUSIC_HUSH, MUSIC_RIND, MUSIC_EMBER, MUSIC_NURSERY, MUSIC_OBSIDIAN,
 MUSIC_GREAT_UNDERWOOD, MUSIC_GREAT_STILL_SEA, MUSIC_GREAT_DRIFT,
 MUSIC_GREAT_WORKS, MUSIC_GREAT_HUSH, MUSIC_MEETING,
 MUSIC_END_ONE, MUSIC_END_ALL) = range(1, 20)

# Sandbox piece IDs matching audio.h.
(MUSIC_SAND_MORNING, MUSIC_SAND_DAY, MUSIC_SAND_EVENING, MUSIC_SAND_NIGHT,
 MUSIC_SAND_CAVE, MUSIC_SAND_DEEP, MUSIC_SAND_WATER, MUSIC_SAND_HIGH,
 MUSIC_SAND_HOLLOW_GLOW, MUSIC_SAND_HOLLOW_EMBER, MUSIC_SAND_HOLLOW_BELL,
 MUSIC_SAND_EDGE, MUSIC_SAND_FIGHT, MUSIC_SAND_GUARD_SURFACE,
 MUSIC_SAND_GUARD_HOLLOW, MUSIC_SAND_ECLIPSE) = range(20, 36)

# Moment IDs matching audio.h.
(MOMENT_LAMP, MOMENT_SUN, MOMENT_HEART, MOMENT_SHARD_START, MOMENT_SHARD_END,
 MOMENT_MOTE, MOMENT_FOUND, MOMENT_PICK, MOMENT_HURT, MOMENT_LAMP_OUT,
 MOMENT_SAND_HEART, MOMENT_SAND_GATE, MOMENT_SAND_STAR, MOMENT_SAND_RECIPE,
 MOMENT_SAND_SLEEP, MOMENT_SAND_WAKE) = range(1, 17)

NOTE_WORLD_PITCH = 1
NOTE_WORLD_INST = 2

# The eight people: (MIDI note, instrument) in exact order 1..8.
# 1..7 form F#m11 (A4, C#5, F#5, E5, B4, F#3, F#4);
# 8 adds D3 below all of them, turning the chord into sunlit Dmaj13.
EIGHT_NOTES = [69, 73, 78, 76, 71, 54, 66, 50]
EIGHT_INSTS = [REED, GLASS, WHISTLE, BOX, HUM, BRONZE, PLUCK, BOW]
SEVEN_NOTES = EIGHT_NOTES[:7]

# Diatonic chord pitch-class sets in F# natural minor / D major (plus modal colors).
CHORD_PCS = {
    "F#m7":  (6, 9, 1, 4),
    "F#m11": (6, 9, 1, 4, 11),
    "Dmaj7": (2, 6, 9, 1),
    "Dmaj9": (2, 6, 9, 1, 4),
    "Dmaj13": (2, 6, 9, 1, 4, 11),
    "Bm7":   (11, 2, 6, 9),
    "Bm9":   (11, 2, 6, 9, 1),
    "Bm11":  (11, 2, 6, 9, 4),
    "A6":    (9, 1, 4, 6),
    "Aadd9": (9, 1, 4, 11),
    "A69":   (9, 1, 4, 6, 11),
    "Em7":   (4, 7, 11, 2),
    "Em9":   (4, 7, 11, 2, 6),
    "Eadd9": (4, 8, 11, 6),
    "Esus2": (4, 11, 6),
    "C#m7":  (1, 4, 8, 11),
    "Gmaj7": (7, 11, 2, 6),
    "Gmaj9": (7, 11, 2, 6, 9),
    "D5":    (2, 9),
    "F#5":   (6, 1),
    "A5":    (9, 4),
    "B5":    (11, 6),
}

CHORD_ROOT = {
    "F#m7": 6, "F#m11": 6, "Dmaj7": 2, "Dmaj9": 2, "Dmaj13": 2,
    "Bm7": 11, "Bm9": 11, "Bm11": 11, "A6": 9, "Aadd9": 9, "A69": 9,
    "Em7": 4, "Em9": 4, "Eadd9": 4, "Esus2": 4, "C#m7": 1,
    "Gmaj7": 7, "Gmaj9": 7, "D5": 2, "F#5": 6, "A5": 9, "B5": 11,
}


def bass_of(chord_name, low=36, high=52):
    """Return the root MIDI note of chord_name placed between low and high."""
    r = CHORD_ROOT[chord_name]
    for m in range(low, high + 1):
        if m % 12 == r:
            return m
    return low + r


def voice_chord(chord_name, low=54, high=74, count=3, prev=None):
    """Choose `count` smooth open notes of chord_name within [low, high]."""
    pcs = CHORD_PCS[chord_name]
    cands = [m for m in range(low, high + 1) if m % 12 in pcs]
    best = None
    for i in range(len(cands)):
        picked = [cands[i]]
        used_pc = {cands[i] % 12}
        for m in cands[i + 1:]:
            if m % 12 not in used_pc and m - picked[-1] >= 2:
                picked.append(m)
                used_pc.add(m % 12)
                if len(picked) == count:
                    break
        if len(picked) < min(count, len(pcs)):
            continue
        if prev and len(prev) == len(picked):
            cost = sum(abs(a - b) for a, b in zip(picked, prev))
        else:
            mid = (low + high) * 0.5
            cost = abs(sum(picked) / len(picked) - mid)
        if best is None or cost < best[0]:
            best = (cost, picked)
    return best[1] if best else cands[:count]


def nearest_in(pitch, chord_name):
    """Snap a MIDI pitch to the closest pitch class in chord_name."""
    pcs = CHORD_PCS[chord_name]
    for d in range(12):
        if (pitch - d) % 12 in pcs:
            return pitch - d
        if (pitch + d) % 12 in pcs:
            return pitch + d
    return pitch


class Track:
    """One synced layer of a piece, storing notes timed in milliseconds."""

    def __init__(self, ms, again_ms=0.0):
        self.ms = float(ms)
        self.again = -1 if again_ms is None else float(again_ms)
        self.notes = []

    def play(self, inst, at_ms, dur_ms, pitch, loud, shift=0.0, bend=0, spare=0):
        """Add one note event clipped cleanly to track bounds."""
        if at_ms < 0 or at_ms >= self.ms or loud < 1:
            return
        whole = int(round(pitch))
        shift_b = int(round((pitch - whole + shift) * 64.0)) + 128
        self.notes.append((
            int(at_ms / BLOCK_MS),
            max(1, min(65535, int(dur_ms / BLOCK_MS))),
            int(inst),
            max(12, min(115, whole)),
            max(1, min(255, int(round(loud)))),
            max(0, min(255, shift_b)),
            max(0, min(255, int(round(bend)) + 128)),
            int(spare),
        ))


class Piece:
    """A layered music piece with up to TRACKS (9) synchronized tracks."""

    def __init__(self, number, beat_ms, beats_per_bar=4, on=1, fade_ms=2200, gain=1.0, lead_ms=400.0):
        self.number = number
        self.beat = float(beat_ms)
        self.bpb = int(beats_per_bar)
        self.on = int(on)
        self.fade = int(fade_ms / BLOCK_MS)
        self.gain = float(gain)
        self.lead = int(lead_ms / BLOCK_MS)
        self.tracks = []
        self.rng = random.Random(7000 + number * 37)

    def bar_ms(self, bars=1.0):
        """Convert bars to milliseconds."""
        return bars * self.bpb * self.beat

    def track(self, bars, again_bars=0.0):
        """Create and append a synced track of `bars` bars."""
        again = None if again_bars is None else self.bar_ms(again_bars)
        t = Track(self.bar_ms(bars), again)
        self.tracks.append(t)
        if len(self.tracks) > TRACKS:
            raise ValueError("Piece %d exceeds %d tracks" % (self.number, TRACKS))
        return t

    def v(self, loud, spread=0.08):
        """Humanize note velocity around loud * self.gain."""
        return loud * self.gain * (1.0 + self.rng.uniform(-spread, spread))

    def jitter(self, max_ms=18.0):
        """Tiny human timing offset in milliseconds."""
        return self.rng.uniform(0.0, max_ms)


class Moment:
    """An immediate one-shot musical moment (lamp, sun swell, heart, shard, etc.)."""

    def __init__(self, number, seconds, duck=4096):
        self.number = number
        self.ms = float(seconds) * 1000.0
        self.duck = int(duck)
        self.track = Track(self.ms, None)

    def play(self, inst, at_s, dur_s, pitch, loud, shift=0.0, bend=0, spare=0):
        """Add one note to the moment in seconds."""
        self.track.play(inst, at_s * 1000.0, dur_s * 1000.0, pitch, loud, shift, bend, spare)
