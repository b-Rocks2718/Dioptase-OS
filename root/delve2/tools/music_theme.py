"""Core musical DNA and score-building primitives for DELVE 2.

Defines the lullaby scale-degree motif (LIGHT, DARK, OPEN, CLOSE, WAKE, SLEEP,
HELLO, GOODBYE), place keys, instrument IDs matching score.h, modal chord
voicing helpers, and Track/Piece/Moment builders shared by music_moments.py,
music_places.py, music_bosses.py, music_ending.py, and gen_music.py.
"""
import random

MAGIC = 0x3244554D                   # "MUD2"
PIECES = 20
MOMENTS = 20
TRACKS = 6
NOTE_MAX = 65536
BLOCK_MS = 4.0

# Instruments matching score.h.
(STAFF, STONE_CHOIR, ORGAN_PIPE, CAVE_HUM, DUST_BOX, HARMONIUM, BOWED_SAW,
 MEN_CHOIR, CLAPPER_BELL, BARREL_ORGAN, WOOD_FLUTE, UPRIGHT_PIANO, ONE_STRING,
 SUN_BRASS, STONE_PERC, BREATH_PAD) = range(16)

# Piece IDs matching audio.h.
(MUSIC_TITLE, MUSIC_HOME, MUSIC_WORKINGS, MUSIC_HALLS, MUSIC_SEA, MUSIC_WOOD,
 MUSIC_HOUSE, MUSIC_SMALL, MUSIC_BOSS_DOG, MUSIC_BOSS_PRECENTOR,
 MUSIC_BOSS_FISH, MUSIC_BOSS_SUN, MUSIC_BOSS_MOTHER,
 MUSIC_END_GAME, MUSIC_END_ASCENT, MUSIC_CREDITS) = range(1, 17)

# Moment IDs matching audio.h.
(MOMENT_CRYSTAL_0, MOMENT_CRYSTAL_1, MOMENT_CRYSTAL_2, MOMENT_CRYSTAL_3,
 MOMENT_CRYSTAL_4, MOMENT_FLAME, MOMENT_RING, MOMENT_HURT, MOMENT_DIE,
 MOMENT_BREAK_SIGN, MOMENT_GREAT_WORD, MOMENT_DOOR_FIRST, MOMENT_SECRET,
 MOMENT_BED, MOMENT_KIND, MOMENT_SCENE) = range(1, 17)

NOTE_KEY_DEG = 1
NOTE_CLEAR = 2

# Semitone offsets for scale degrees 1..8 in major and natural minor.
MAJOR_SCALE = (0, 2, 4, 5, 7, 9, 11, 12)
MINOR_SCALE = (0, 2, 3, 5, 7, 8, 10, 12)

# The eight-bar lullaby in 3/4 time as (bar, beat, dur_beats, scale_degree):
# LIGHT (8 5) - DARK (3 1) - OPEN (8 5 1) - CLOSE (8 3 1) -
# WAKE (1 5 8) - SLEEP (1 3 8) - HELLO (8 6) - GOODBYE (1).
LULLABY_34 = [
    (0, 0.0, 1.9, 8), (0, 2.0, 0.95, 5),
    (1, 0.0, 1.9, 3), (1, 2.0, 0.95, 1),
    (2, 0.0, 0.95, 8), (2, 1.0, 0.95, 5), (2, 2.0, 0.95, 1),
    (3, 0.0, 0.95, 8), (3, 1.0, 0.95, 3), (3, 2.0, 0.95, 1),
    (4, 0.0, 0.95, 1), (4, 1.0, 0.95, 5), (4, 2.0, 0.95, 8),
    (5, 0.0, 0.95, 1), (5, 1.0, 0.95, 3), (5, 2.0, 0.95, 8),
    (6, 0.0, 1.9, 8), (6, 2.0, 0.95, 6),
    (7, 0.0, 2.8, 1),
]

# Place keys matching synth.c: (root_midi, is_minor).
PLACE_KEYS = {
    MUSIC_TITLE: (60, False),
    MUSIC_HOME: (57, True),
    MUSIC_WORKINGS: (62, True),
    MUSIC_HALLS: (64, True),
    MUSIC_SEA: (60, True),
    MUSIC_WOOD: (65, True),
    MUSIC_HOUSE: (57, True),
    MUSIC_SMALL: (60, False),
    MUSIC_BOSS_DOG: (62, True),
    MUSIC_BOSS_PRECENTOR: (64, True),
    MUSIC_BOSS_FISH: (60, True),
    MUSIC_BOSS_SUN: (65, False),
    MUSIC_BOSS_MOTHER: (60, False),
    MUSIC_END_GAME: (60, False),
    MUSIC_END_ASCENT: (60, False),
    MUSIC_CREDITS: (60, False),
}


def deg(root, minor, d, oct_shift=0):
    """Return the MIDI pitch for scale degree d (1-based, may exceed 1..8)."""
    scale = MINOR_SCALE if minor else MAJOR_SCALE
    idx = d - 1
    while idx < 0:
        idx += 7
        oct_shift -= 1
    while idx >= 7:
        idx -= 7
        oct_shift += 1
    return root + scale[idx] + oct_shift * 12


def chord(root, minor, degrees, oct_shift=0):
    """Return a list of MIDI pitches for a tuple of scale degrees."""
    return [deg(root, minor, d, oct_shift) for d in degrees]


class Track:
    """One synced layer of a piece, storing notes timed in milliseconds."""

    def __init__(self, ms, again_ms=0.0):
        """Initialize a note track of length `ms` that loops back to `again_ms` (or None for one-shot)."""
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
            max(18, min(112, whole)),
            max(1, min(255, int(round(loud)))),
            max(0, min(255, shift_b)),
            max(0, min(255, int(round(bend)) + 128)),
            int(spare),
        ))


class Piece:
    """A layered music piece with up to TRACKS (6) synchronized tracks."""

    def __init__(self, number, beat_ms, beats_per_bar=3, on=1, fade_ms=2200, gain=1.0, lead_ms=320.0):
        """Configure a layered music piece with tempo, bar meter, default mask, crossfade time, and master gain."""
        self.number = number
        self.beat = float(beat_ms)
        self.bpb = int(beats_per_bar)
        self.on = int(on)
        self.fade = int(fade_ms / BLOCK_MS)
        self.gain = float(gain)
        self.lead = int(lead_ms / BLOCK_MS)
        self.tracks = []
        self.rng = random.Random(9100 + number * 41)

    def bar_ms(self, bars=1.0):
        """Convert bars to milliseconds."""
        return bars * self.bpb * self.beat

    def beat_at(self, bar, beat=0.0):
        """Return millisecond position for (bar, beat)."""
        return (bar * self.bpb + beat) * self.beat

    def track(self, bars, again_bars=0.0):
        """Create and append a synced track of `bars` bars."""
        again = None if again_bars is None else self.bar_ms(again_bars)
        t = Track(self.bar_ms(bars), again)
        self.tracks.append(t)
        if len(self.tracks) > TRACKS:
            raise ValueError("Piece %d exceeds %d tracks" % (self.number, TRACKS))
        return t

    def v(self, loud, spread=0.07):
        """Humanize note velocity around loud * self.gain."""
        return loud * self.gain * (1.0 + self.rng.uniform(-spread, spread))

    def jitter(self, max_ms=16.0):
        """Tiny human timing offset in milliseconds."""
        return self.rng.uniform(0.0, max_ms)


class Moment:
    """An immediate one-shot musical moment (crystal, break sign, flame, etc.)."""

    def __init__(self, number, seconds, duck=4096):
        """Create a one-shot musical moment of duration `seconds` that ducks background music by `duck` (Q12)."""
        self.number = number
        self.ms = float(seconds) * 1000.0
        self.duck = int(duck)
        self.track = Track(self.ms, None)

    def play(self, inst, at_s, dur_s, pitch, loud, shift=0.0, bend=0, spare=0):
        """Add one note to the moment in seconds, calibrated cleanly above -20 LUFS music."""
        self.track.play(inst, at_s * 1000.0, dur_s * 1000.0, pitch, loud * 0.78, shift, bend, spare)
