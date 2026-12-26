"""Compose the music and write data/music.dat (see score.h).

    python3 tools/gen_music.py          (after tools/gen_voice.py: it reads where the song begins in voice.dat)

Everything is made of the tune of the four (tools/tune.py): each place from
the part of the one who lives there, the hall where they meet from all four,
the song at the end (song.py) from all of it. A piece has up to eight layers
that go round by themselves, of different lengths, so that a place takes
minutes to repeat itself; the game turns layers on and off (audio_layers), so a
place grows as the player gets further. Times are written in beats of the piece
(three to a bar) and turned into blocks of 4 ms here.

Music here is mostly quiet and sparse, for puzzles need thinking.
"""
import os
import random
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import tune
from tune import BARS, BEATS, IDLE as T_IDLE, YIELD as T_YIELD, SPIN as T_SPIN, HALT as T_HALT

MAGIC = 0x3253554D                   # "MUS2"
PIECES = 16
TRACKS = 8
NOTE_MAX = 32768
BLOCK_MS = 4
(CELESTA, PIZZ, HARP, BOX, PAD, WARM, BASS, GLASS, WHISTLE, BELL, AIR, CELLO, FLAKE, PIANO, PULSE, TICK) = range(16)
HUM, SING = 200, 210
IDLE, YIELD, SPIN, HALT = range(4)

(TITLE, PROLOGUE, HUB, HOTEL, WHEEL, STATION, BRIDGE, KERNEL, CLIMAX_YIELD, CLIMAX_SPIN, CLIMAX_HALT,
 DESK, SONG, AFTER, TRAILER) = range(1, 16)
TUNE = T_IDLE + [tune.IDLE_UPBEAT]   # IDLE's part with the upbeat of the next round


class Track:
    """A layer: notes in ms from its beginning, and how it goes round."""

    def __init__(self, ms, again=0.0):
        """A layer of ms milliseconds that goes on from again ms (-1: plays once)."""
        self.ms, self.again = ms, again
        self.notes = []
        self.grid = 0                # bar where the tune's first bar falls, for tools/harmony.py; None: its own

    def play(self, sound, at, ms, pitch, loud, shift=0.0, bend=0):
        """One note; pitch in semitones and may have a fraction; bend is where
        it glides to over its length, in semitones."""
        if at < 0 or at >= self.ms or loud < 1:
            return
        whole = int(round(pitch))
        shift = int(round((pitch - whole + shift) * 64)) + 128
        self.notes.append((int(at / BLOCK_MS), max(1, min(65535, int(ms / BLOCK_MS))), sound, whole,
                           max(1, min(255, int(loud))), max(0, min(255, shift)), max(0, min(255, int(round(bend)) + 128))))


class Piece:
    """Up to eight tracks with a beat of beat_ms, three to a bar."""

    def __init__(self, number, beat_ms, on=1, fade_ms=2000, duck=1, gain=1.0, lead_ms=440.0):
        """Piece number, its beat, the layers heard at first, the time a layer
        takes to fade, whether it steps back for speech, a loudness for all its
        notes, and how long it waits after the piece before (0 for one that
        keeps time with what is seen)."""
        self.number, self.beat, self.on, self.fade, self.duck, self.gain = number, beat_ms, on, fade_ms, duck, gain
        self.lead = lead_ms
        self.tracks = []
        self.rng = random.Random(4000 + number)

    def track(self, bars, again_bars=0.0):
        """A new layer of so many bars that goes round from again_bars on (or
        plays once if again_bars is None)."""
        t = Track(bars * BEATS * self.beat, -1 if again_bars is None else again_bars * BEATS * self.beat)
        self.tracks.append(t)
        if len(self.tracks) > TRACKS:
            raise ValueError("piece %d has more than %d layers" % (self.number, TRACKS))
        return t

    def about(self, loud, by=0.1):
        """The same loudness as a hand would play it."""
        return loud * self.gain * (1 + self.rng.uniform(-by, by))


def place(piece, track, part, sound, at_bar=0, up=0, loud=100, hold=1.0, accent=None, human=0.08, late=0.0):
    """Lay notes (beat, beats, pitch) into a track from bar at_bar on: moved up
    by `up` semitones, each held for `hold` of its length. accent(beat,
    beats, pitch) may give a loudness of its own, 0 to leave a note out; late
    is how far a hand may come after the beat, in beats."""
    for beat, beats, pitch in part:
        level = accent(beat, beats, pitch) if accent else loud
        if level <= 0:
            continue
        t = (at_bar * BEATS + beat + (piece.rng.uniform(0, late) if late else 0)) * piece.beat
        track.play(sound, t, beats * piece.beat * hold, pitch + up, piece.about(level, human))


def hum_part(piece, track, who, part, at_bar=0, up=0, loud=110, hold=1.0):
    """One of the four hums notes."""
    place(piece, track, part, HUM + who, at_bar, up, loud, hold, human=0.04)


def on_beat(beat, k):
    """Whether a beat is the k-th of its bar (0, 1, 2)."""
    return abs(beat - (int(beat // BEATS) * BEATS + k)) < 1e-6


# ---- Before anything ---------------------------------------------------------
def title():
    """IDLE's tune, slowly, on struck crystal over a soft choir: the chorus of
    the first game's song, and nothing under it but its chords. Layer 1:
    somebody far away hums the answers."""
    p = Piece(TITLE, 760.0, on=1)
    tunes, hum = p.track(20), p.track(20)
    tunes.grid = hum.grid = 2
    place(p, tunes, TUNE, BELL, 2, 12, 112, hold=1.4)
    pad = None
    for bar in range(BARS + 4):
        c = tune.CHORDS[bar % BARS] if bar < BARS else ["Bb", "Bbm", "F", "F"][bar - BARS]
        notes = voicing(tune.chord(c)[1], 53, 67, pad)
        pad = notes
        for k, n in enumerate(notes):
            tunes.play(PAD, (bar + 2) * BEATS * p.beat % tunes.ms + k * 90, BEATS * p.beat * 0.98, n, p.about(58))
        tunes.play(WARM, (bar + 2) * BEATS * p.beat % tunes.ms, BEATS * p.beat * 0.98, notes[0] - 12, p.about(64))
    hum_part(p, hum, YIELD, T_YIELD, 2, -12, 48, hold=1.3)
    return p


def voicing(pcs, low, high, last=None):
    """A chord as three or four notes between low and high, near the last one."""
    best = None
    for start in range(low, high):
        if start % 12 not in pcs:
            continue
        notes = [start]
        n = start
        while len(notes) < min(len(pcs), 4):
            n += 1
            if n % 12 in pcs and n % 12 not in [m % 12 for m in notes]:
                notes.append(n)
        if notes[-1] > high:
            continue
        cost = sum(abs(a - b) for a, b in zip(notes, last)) if last else abs(sum(notes) / len(notes) - (low + high) / 2)
        if best is None or cost < best[0]:
            best = (cost, notes)
    return best[1]


# ---- IDLE's place --------------------------------------------------------------
def prologue():
    """IDLE's halls, from IDLE's part alone. Its tune, a phrase or two a round
    with room between, each phrase where it belongs in the tune; under it the
    first notes of its bars, slow, as a bass; its long notes again on the
    celesta a beat later, the way IDLE's rooms lead back into themselves; its
    notes broken into eighths. Layer 4 is somebody humming behind a crack: an
    answer that fits. Layer 0 stands alone; 0 and 1 together take five minutes
    to come round."""
    p = Piece(PROLOGUE, 640.0, on=0x01)
    sparse, low, canon, broken, crack = p.track(32), p.track(80), p.track(64), p.track(80), p.track(16)
    # 0: the tune on the piano: phrases 1 and 3 in the first round, 2 and 4 in
    # the second; under the rests the first note of each bar, low and soft, so
    # that the layer stands alone.
    for k, phrases in enumerate(((0, 2), (1, 3))):
        for t, b, x in tune.firsts(T_IDLE):
            if int(t // BEATS) // 4 not in phrases:
                sparse.play(WARM, (k * 16 * BEATS + t) * p.beat, b * p.beat * 0.98, x - 12, p.about(40, 0.05))
        # And very sparse, high above: one glass note in a phrase, where the tune holds.
        for bar in (2, 6, 10, 14):
            notes = [n for n in T_IDLE if int(n[0] // BEATS) == bar and n[1] >= 2]
            if notes and (k + bar // 4) % 2 == 0:
                t, b, x = notes[0]
                sparse.play(GLASS, (k * 16 * BEATS + t + 1) * p.beat, 2.6 * p.beat, fit(x + 24, bar), p.about(30, 0.05))
    for k, phrases in enumerate(((0, 2), (1, 3))):
        for ph in phrases:
            notes = tune.in_bars(T_IDLE, range(ph * 4, ph * 4 + 4))
            if ph == 0:
                notes = [tune.IDLE[0]] + notes
            elif ph * 4 - 1 >= 0:
                notes = [n for n in T_IDLE if abs(n[0] - (ph * 4 * BEATS - 1)) < 1e-6] + notes
            place(p, sparse, notes, PIANO, k * 16, 12, 92, hold=1.1, late=0.04)
    # 1: the first note of each of its bars, held, five rounds: low, higher, silent, low, every other bar.
    for k in range(5):
        firsts = tune.firsts(T_IDLE)
        if k == 2:
            continue
        if k == 4:
            firsts = [n for n in firsts if int(n[0] // BEATS) % 2 == 0]
        place(p, low, firsts, WARM, k * 16, -12 if k != 1 else 0, 58 if k != 1 else 44, hold=0.98 if k != 4 else 1.9)
    # 2: every long note of the tune comes back a beat later, high, on the
    # celesta, still in its bar: the second and fourth round.
    for k in (1, 3):
        echoes = [(t + 1, b - 1, x) for t, b, x in T_IDLE if b >= 2]
        place(p, canon, echoes, CELESTA, k * 16, 24, 50, hold=0.8, late=0.03)
    # 3: each note of the tune as eighths: the note and its octave, a music box, two rounds of five.
    for k in (1, 4):
        for beat, beats, pitch in T_IDLE:
            for e in range(int(beats * 2)):
                broken.play(BOX, ((k * 16) * BEATS + beat + e * 0.5) * p.beat, p.beat * 0.45, pitch + (24 if e % 2 else 12),
                            p.about(40 if e else 50))
    # 4: behind the crack, YIELD hums its answers.
    hum_part(p, crack, YIELD, T_YIELD, 0, -12, 70, hold=1.2)
    return p


# ---- The hall where they meet ----------------------------------------------
def hub():
    """Thirty-two bars: the four parts as instruments (layers 0..3), then each
    of the four humming its own (layers 4..7). The second round is not the
    first: the tune is the same, how it is played is not."""
    p = Piece(HUB, 620.0, on=0x01)
    idle, yld, spin, halt = (p.track(32) for _ in range(4))
    hums = [p.track(32) for _ in range(4)]
    for k in range(2):
        at = k * 16
        # Spread as a choir would be: YIELD's answers high above the tune,
        # SPIN's wheel turning under it, HALT at the bottom.
        place(p, idle, TUNE, PIANO if k == 0 else CELESTA, at, 12, 100 if k == 0 else 80, hold=0.95, late=0.03)
        place(p, yld, T_YIELD, GLASS if k == 0 else PIZZ, at, 12 if k == 0 else 0, 64 if k == 0 else 56, hold=0.9)
        place(p, spin, T_SPIN, HARP, at, -12, 46,
              accent=lambda b, n, x: 56 if on_beat(b, 0) else 42, hold=0.8)
        if k == 1:
            place(p, halt, T_HALT, CELLO, at, 12, 70, hold=0.98)
        place(p, halt, T_HALT, BASS, at, 0, 56, hold=0.6)
        hum_part(p, hums[IDLE], IDLE, TUNE, at, 0, 100)
        hum_part(p, hums[YIELD], YIELD, T_YIELD, at, -12, 92, hold=1.2)
        hum_part(p, hums[SPIN], SPIN, T_SPIN, at, -12, 84)
        hum_part(p, hums[HALT], HALT, T_HALT, at, 0, 108)
    return p


# ---- YIELD's hotel ---------------------------------------------------------------
def fit(pitch, bar):
    """The note of a bar's chord nearest to pitch, the lower one of two."""
    pcs = tune.chord(tune.CHORDS[bar % BARS])[1]
    for d in range(12):
        if (pitch - d) % 12 in pcs:
            return pitch - d
        if (pitch + d) % 12 in pcs:
            return pitch + d
    return pitch


def hotel():
    """A polite waltz in an empty hall, from YIELD's answers. The pizzicato plays
    only the second and third beat, as YIELD does, so the waltz never has its
    first one; the celesta has the answers; a music box answers the answers a
    bar later, in the holes; a bass plucks under them; a glass harmonica holds
    one now and then. Layers 2..4 come as the player gets further; 0 and 1
    together take seven minutes to come round."""
    p = Piece(HOTEL, 560.0, on=0x03)
    pizz, cel, box, bass, glass = p.track(48), p.track(80), p.track(48), p.track(32), p.track(80)
    for k in range(3):
        for beat, beats, pitch in T_YIELD:
            bar = int(beat // BEATS)
            # 0: the answer and a note of its chord below it, plucked, short; the
            # third round only the answer, an octave up.
            at = (k * 16 * BEATS + beat) * p.beat
            if k < 2:
                pizz.play(PIZZ, at, p.beat * 0.5, pitch - 12, p.about(62 if on_beat(beat, 1) else 54))
                pizz.play(PIZZ, at + 12, p.beat * 0.5, tune.below(pitch - 12, bar, 2 if k == 0 else 1), p.about(48))
            else:
                pizz.play(PIZZ, at, p.beat * 0.4, pitch, p.about(46))
    for k in range(2):
        for beat, beats, pitch in T_YIELD:
            bar = int(beat // BEATS)
            # 3: the lower note of each answer, two octaves down, on its first beat.
            if on_beat(beat, 1) and (k == 0 or bar % 2):
                low = min(n[2] for n in tune.in_bars(T_YIELD, [bar]))
                bass.play(PIZZ, (k * 16 * BEATS + beat) * p.beat, p.beat * 0.9, low - 24, p.about(58))
    # 1: the answers on the celesta, five rounds: plain, ornamented, an octave
    # down and sparse, silent, plain again an octave up.
    for k in range(5):
        for beat, beats, pitch in T_YIELD:
            at = (k * 16 * BEATS + beat) * p.beat
            if k == 0 or k == 1:
                cel.play(CELESTA, at, p.beat * 0.7, pitch, p.about(66 if k == 0 else 58))
                if k == 1 and on_beat(beat, 2) and p.rng.random() < 0.5:
                    cel.play(CELESTA, at + p.beat * 0.5, p.beat * 0.4, pitch + 12, p.about(36))
            elif k == 2 and on_beat(beat, 1):
                cel.play(CELESTA, at, p.beat * 1.6, pitch - 12, p.about(54))
            elif k == 4:
                cel.play(CELESTA, at, p.beat * 0.6, pitch + 12, p.about(40))
    # 2: the music box, one bar late, on notes of the chord it lands in.
    for k in range(3):
        for beat, beats, pitch in T_YIELD:
            bar = int(beat // BEATS) + 1
            if k == 2 and bar % 2:
                continue
            box.play(BOX, ((k * 16) * BEATS + beat + BEATS) * p.beat % box.ms, p.beat * 0.6, fit(pitch, bar) + 12, p.about(44))
    # 4: one bar in five, the first note of its answer held to the bar's end.
    for bar in range(0, 80, 5):
        notes = sorted(tune.in_bars(T_YIELD, [bar % 16]))
        if notes:
            t, b, x = notes[0]
            glass.play(GLASS, (bar * BEATS + t % BEATS) * p.beat, (BEATS - t % BEATS) * p.beat, x - 12, p.about(44))
    return p


# ---- SPIN's wheel ----------------------------------------------------------------
def wheel():
    """Light, quick, plucked, never loud: SPIN's wheel on the harp, three rounds
    that differ in where they lean; under it the same line at half the speed,
    plucked, which comes and goes; a music box that runs about a third above
    and an eighth behind it, on notes of the chord, now and then; the tops of the wheel as a slow tune on the
    celesta; and very long glass notes from where each bar's climb begins.
    Layers 0 and 1 together take five minutes to come round."""
    p = Piece(WHEEL, 440.0, on=0x03)
    harp, half, shadow, tops, glass = p.track(48), p.track(80), p.track(48), p.track(16), p.track(80)
    leans = (lambda b: 60 if on_beat(b, 0) else 46,
             lambda b: 58 if on_beat(b, 1) else 44,
             lambda b: 56 if abs(b * 2 - round(b * 2)) < 1e-6 and round(b * 2) % 2 else 42)
    for k in range(3):
        lean = leans[k]
        place(p, harp, T_SPIN, HARP, k * 16, 12 if k == 1 else 0, 50, hold=0.9, accent=lambda b, n, x: lean(b))
    # 1: every other note, an octave down: rounds 1, 2 and 4 of five.
    quarters = [(t, 1.0, x) for t, n, x in T_SPIN if abs(t - round(t)) < 1e-6]
    for k in (0, 1, 3):
        place(p, half, quarters, PIZZ, k * 16, -12, 48 if k != 3 else 40, hold=0.8)
    # 2: a third above, an eighth behind, in bars chosen at random: three rounds.
    for k in range(3):
        bars = set(p.rng.sample(range(BARS), 6))
        for t, n, x in T_SPIN:
            if int(t // BEATS) not in bars or (t % BEATS) >= 2.5:
                continue
            up = fit(tune.scale_step(x, 2), int((t + 0.5) // BEATS))
            shadow.play(BOX, ((k * 16) * BEATS + t + 0.5) * p.beat, p.beat * 0.45, up + 12, p.about(30))
    # 3: the top of every bar's climb.
    place(p, tops, tune.tops(T_SPIN), CELESTA, 0, 12, 48, hold=0.5)
    # 4: the first note of every other bar, five rounds long.
    lows = [n for n in tune.firsts(T_SPIN) if int(n[0] // BEATS) % 2 == 0]
    for k in range(5):
        if k in (1, 3):
            place(p, glass, [(t, 6, x) for t, b, x in lows], GLASS, k * 16, -12, 36, hold=0.95)
    return p


# ---- HALT's station ------------------------------------------------------------
def station():
    """Time stands still: each of HALT's notes is a chord of ten seconds and
    more, open and cold (the note, its fifth, its octave), and the next one
    comes in so slowly that nobody notices it has changed. Under it the cello
    holds the note; the third of the chord comes late, high, in glass; snow
    glints now and then; and HALT hums its note, very softly, frozen."""
    p = Piece(STATION, 4200.0, on=0x03, fade_ms=6000)  # a bar of 12.6 s
    pad, cello, third, snow, frozen = p.track(16), p.track(32), p.track(16), p.track(32), p.track(16)
    for beat, beats, pitch in T_HALT:
        bar = int(beat // BEATS)
        t = beat * p.beat
        ms = beats * p.beat
        for k, up in enumerate((12, 19, 24)):
            pad.play(AIR, t + k * 900, ms + 3000 - k * 900, pitch + up, p.about(60 - k * 6, 0.05))
        # The cello: the second round an octave lower, and only where the bass moves down.
        cello.play(CELLO, t, ms * 1.02, pitch + 12, p.about(52, 0.05))
        if bar == 0 or pitch < T_HALT[bar - 1][2]:
            cello.play(CELLO, t + 16 * BEATS * p.beat, ms * 1.02, pitch, p.about(48, 0.05))
        root, pcs = tune.chord(tune.CHORDS[bar])
        thirds = [n for n in range(pitch + 26, pitch + 40) if n % 12 in pcs and (n - root) % 12 in (3, 4)]
        if thirds:
            third.play(GLASS, t + ms * 0.45, ms * 0.6, thirds[0], p.about(34, 0.05))
        frozen.play(HUM + HALT, t, ms, pitch, p.about(70, 0.03))
    for k in range(2):
        for bar in range(BARS):
            for _ in range(p.rng.choice((0, 1, 1, 2))):
                n = p.rng.choice(tune.chord_notes(bar, 84, 98))
                snow.play(FLAKE, ((k * 16 + bar) * BEATS + p.rng.uniform(0, 3)) * p.beat, 400, n, p.about(30, 0.3))
    return p


# ---- Between two realms ------------------------------------------------------------
def bridge():
    """The four parts, one to a layer (0 IDLE, 1 YIELD, 2 SPIN, 3 HALT), and the
    four humming them (4..7). The game turns on two: their tunes fit."""
    p = Piece(BRIDGE, 600.0, on=0)
    tracks = [p.track(16) for _ in range(8)]
    place(p, tracks[0], TUNE, PIANO, 0, 12, 92, hold=0.95, late=0.03)
    place(p, tracks[1], T_YIELD, CELESTA, 0, 12, 58, hold=0.8)
    place(p, tracks[2], T_SPIN, HARP, 0, -12, 48, hold=0.8, accent=lambda b, n, x: 58 if on_beat(b, 0) else 44)
    place(p, tracks[3], T_HALT, CELLO, 0, 12, 74, hold=0.98)
    hum_part(p, tracks[4], IDLE, TUNE, 0, 0, 100)
    hum_part(p, tracks[5], YIELD, T_YIELD, 0, -12, 92, hold=1.2)
    hum_part(p, tracks[6], SPIN, T_SPIN, 0, -12, 84)
    hum_part(p, tracks[7], HALT, T_HALT, 0, 0, 108)
    return p


# ---- The kernel ----------------------------------------------------------------------
def kernel():
    """Night, concrete, one lamp: somebody whistles bits of all four parts, as
    one does when nobody listens, with long silences between; every bit comes
    in the bars where it belongs in the tune, so that what is heard together
    fits. Further in a piano answers with HALT's notes, and from far away one
    of the four hums a bar of its own. The whistling alone takes four minutes
    to come round."""
    p = Piece(KERNEL, 600.0, on=0x01, duck=1)
    whistle, piano, far = p.track(128), p.track(48), p.track(80)
    # (round of 16 bars, part, bars of it, moved up)
    bits = [
        (0, TUNE, range(0, 4), 12),
        (1, T_YIELD, range(5, 8), 0),
        (1, T_SPIN, range(13, 14), 0),
        (2, TUNE, range(8, 12), 12),
        (3, T_HALT, range(0, 4), 36),
        (4, T_YIELD, range(9, 12), 0),
        (5, TUNE, range(12, 16), 12),
        (6, T_SPIN, range(2, 4), 0),
        (6, TUNE, range(8, 10), 12),
        (7, T_YIELD, range(13, 16), 0),
    ]
    for k, part, bars, up in bits:
        notes = tune.in_bars(part, bars)
        if part is T_SPIN:
            # SPIN's eighths whistled lazily: every other one, held.
            notes = [(t, 1.0, x) for t, b, x in notes if abs(t - round(t)) < 1e-6]
        place(p, whistle, notes, WHISTLE, k * 16, up, 70, hold=0.92, late=0.08)
    for bar in range(0, 48, 3):
        n = [x for t, b, x in T_HALT if int(t // BEATS) == bar % 16]
        if n and p.rng.random() < 0.6:
            piano.play(PIANO, bar * BEATS * p.beat, BEATS * p.beat * 2, n[0] + 24, p.about(50))
    for k, (who, part, bars, up) in enumerate([(YIELD, T_YIELD, (2, 3), -12), (HALT, T_HALT, (4, 5), 0),
                                               (SPIN, T_SPIN, (6,), -12), (IDLE, TUNE, (0, 1), 0)]):
        hum_part(p, far, who, tune.in_bars(part, bars), k * 16, up, 52)
    return p


# ---- The moments when each one is freed ---------------------------------------
def climax_yield():
    """It goes through a door first. For eleven seconds almost nothing: a room
    that holds its breath, a high air that swells a little and is gone a second
    before the end. Then, at 11.5 s, YIELD's first own note, on the first beat:
    celesta, glass, and YIELD itself humming it. Then it takes its time: a little
    tune of its own, made of its answers, but now each on the first beat and
    the bars where it always waited filled with notes of its own; it begins
    without anybody before it and ends at home. Then again, softer, and on and
    on. The piece begins the moment it is asked for."""
    p = Piece(CLIMAX_YIELD, 600.0, on=0x0F, duck=0, lead_ms=0.0)
    first = 11500.0
    bars = 16
    # Bar by bar, (beats, note): its answers moved to the first beat, and in
    # the bars where it used to rest a note of its own.
    own = [[(3, 77)], [(2, 79), (1, 76)], [(2, 76), (1, 72)], [(2, 74), (1, 77)],
           [(3, 74)], [(2, 76), (1, 72)], [(2, 72), (1, 69)], [(2, 72), (1, 75)],
           [(3, 74)], [(2, 77), (1, 73)], [(2, 72), (1, 69)], [(2, 74), (1, 77)],
           [(3, 70)], [(2, 76), (1, 79)], [(2, 77), (1, 72)], [(3, 77)]]
    tune_notes = tune.notes_of(own)
    breath, tunes, voice, glass = (p.track(bars * 2 + 8, None) for _ in range(4))
    for t in (breath, tunes, voice, glass):
        t.grid = None
    # The room holds its breath.
    breath.play(AIR, 1500, 8800, 89, p.about(22, 0.0))
    breath.play(AIR, 3500, 6800, 96, p.about(12, 0.0))
    for k in range(2):
        at = first + k * bars * BEATS * p.beat
        for beat, beats, pitch in tune_notes:
            t = at + beat * p.beat
            loud = 74 if k == 0 else 54
            tunes.play(CELESTA, t, beats * p.beat * 0.9, pitch, p.about(loud * (1.1 if beat == 0 else 1.0), 0.05))
            voice.play(HUM + YIELD, t, beats * p.beat * 0.95, pitch - 12, p.about(88 if k == 0 else 64, 0.03))
            if beats >= 2 or (k == 0 and beat == 0):
                glass.play(GLASS, t, beats * p.beat * 1.4, pitch - 12, p.about(40 if k == 0 else 48, 0.05))
    # Its first note is held longer than the tune would: it has never had one.
    glass.play(GLASS, first, 6 * p.beat, 65, p.about(56, 0.0))
    # The softer second round goes on for as long as the piece is left playing.
    for track in (tunes, voice, glass):
        track.again = first + bars * BEATS * p.beat
        track.ms = first + 2 * bars * BEATS * p.beat
    return p


def climax_spin():
    """It sees who has the lock. The wheel runs faster and faster, eight seconds
    of it, like somebody who counts so as not to think, and at 8.0 s stops dead:
    every note is over by then, and what the game plays in the same instant
    (CUE_HUSH: a great machine runs down, in F) is the rest of the same sound.
    Then twelve seconds of nothing at all. From 21 s on the wheel again at half
    the speed, soft, for as long as one floats. The piece begins the moment it
    is asked for."""
    p = Piece(CLIMAX_SPIN, 440.0, on=0x07, duck=0, lead_ms=0.0)
    run, slow, low = p.track(60, None), p.track(48, 8), p.track(48, 8)
    for t in (run, slow, low):
        t.grid = None
    notes = [x for _, _, x in T_SPIN]
    # Sixty-four notes from 230 ms down to about 55, scaled to end at 8.0 s.
    steps = [230.0 * 0.978 ** k for k in range(64)]
    scale = 8000.0 / sum(steps)
    t = 0.0
    for k, step in enumerate(steps):
        step *= scale
        rise = k / 63.0
        x = notes[k % len(notes)]
        # Plucked and short, so that nothing rings past the stop.
        run.play(PIZZ, t, min(step * 0.9, 8000.0 - t - 30), x, p.about(48 + 40 * rise, 0.05))
        if k % 2 == 0:
            run.play(PIZZ, t, min(step * 0.9, 8000.0 - t - 30), x + 12, p.about(26 + 30 * rise, 0.05))
        if k % 6 == 0:
            run.play(PULSE, t, 120, 41, p.about(60 + 50 * rise, 0.05))
        t += step
    # Silence from 8.0 to 21 s; then at half the speed, soft: a round of
    # sixteen bars that goes round (`again` at bar 8: 21.1 s, from where the
    # track's first half-speed bar begins).
    start = 21100.0
    beat = 880.0
    for t0, b, x in T_SPIN:
        slow.play(CELESTA, start + t0 * beat, b * beat * 0.9, x, p.about(40, 0.05))
    for t0, b, x in tune.firsts(T_SPIN):
        low.play(WARM, start + t0 * beat, b * beat * 0.98, x - 24, p.about(46, 0.05))
    for track in (slow, low):
        track.ms = start + BARS * BEATS * beat
        track.again = start
    return p


def climax_halt():
    """One held chord, the station's own, that breaks at 7.0 s as the snow
    begins to fall: all of it at once, then quietly, and goes on snowing over
    HALT's notes, which move again. The piece begins the moment it is asked for."""
    p = Piece(CLIMAX_HALT, 1500.0, on=0x07, duck=0, fade_ms=3000, lead_ms=0.0)
    chord, fall, snow = p.track(16, None), p.track(16, None), p.track(16, 4)
    for t in (chord, fall, snow):
        t.grid = None
    breaks = 7000.0
    for n in (41, 53, 60, 65, 69, 72):
        chord.play(AIR if n > 55 else CELLO, 0, breaks + 1600, n, p.about(58))
        chord.play(GLASS, 300, breaks + 1300, n + 12, p.about(30))
    # Each note of the chord breaks into snow that falls.
    for i in range(70):
        at = breaks + (p.rng.uniform(0, 1.5) ** 2) * 9000
        n = p.rng.choice([77, 81, 84, 89, 93, 96])
        fall.play(FLAKE, at, 900, n, p.about(52 * (1 - i / 90.0), 0.2), bend=-p.rng.choice((2, 3, 5)))
    # Then it snows quietly over HALT's notes, now one every two beats.
    beats = 2.0
    for k, (t, b, x) in enumerate(T_HALT):
        snow.play(CELLO, (4 * BEATS + k * beats) * p.beat, beats * p.beat, x + 12, p.about(46, 0.05))
    for i in range(40):
        bar = p.rng.randrange(4, 16)
        snow.play(FLAKE, (bar * BEATS + p.rng.uniform(0, 3)) * p.beat, 500, p.rng.choice(tune.chord_notes(bar - 4, 84, 98)), p.about(26, 0.3))
    return p


# ---- At the desk, and after ------------------------------------------------------
def desk():
    """Almost nothing. Far away, the four hum their parts together, slowly, as
    if through a door (the room is the kernel's, with its lamp)."""
    p = Piece(DESK, 900.0, on=0x0F, duck=1)
    hums = [p.track(32) for _ in range(4)]
    for h in hums:
        h.grid = 8
    hum_part(p, hums[IDLE], IDLE, TUNE, 8, 0, 44)
    hum_part(p, hums[YIELD], YIELD, T_YIELD, 8, -12, 38, hold=1.2)
    hum_part(p, hums[SPIN], SPIN, T_SPIN, 8, -12, 30)
    hum_part(p, hums[HALT], HALT, T_HALT, 8, 0, 46)
    return p


def after():
    """The title after everything: the four parts at rest. IDLE's tune on the
    piano; YIELD's answers on the celesta, now on the first beat; SPIN's wheel
    in quarter notes; HALT's notes on the cello; and the four humming along,
    softly."""
    p = Piece(AFTER, 720.0, on=0xFF)
    tracks = [p.track(32) for _ in range(8)]
    for k in range(2):
        at = k * 16
        place(p, tracks[0], TUNE, PIANO, at, 12, 86, hold=1.0, late=0.03)
        place(p, tracks[1], tune.moved(T_YIELD, -1), CELESTA, at, 12, 48, hold=0.9)
        place(p, tracks[2], [(t, 1.0, x) for t, n, x in T_SPIN if abs(t - round(t)) < 1e-6], HARP, at, -12, 44, hold=0.9)
        place(p, tracks[3], T_HALT, CELLO, at, 12, 64, hold=0.98)
        if k == 1:
            hum_part(p, tracks[4], IDLE, TUNE, at, 0, 64)
            hum_part(p, tracks[5], YIELD, tune.moved(T_YIELD, -1), at, -12, 58, hold=1.1)
            hum_part(p, tracks[6], SPIN, [(t, 1.0, x) for t, n, x in T_SPIN if abs(t - round(t)) < 1e-6], at, -12, 52)
            hum_part(p, tracks[7], HALT, T_HALT, at, 0, 70)
    return p


# ---- The song ------------------------------------------------------------------
def song_piece():
    """"Wait for me" (song.py): the four voices and their band. The band plays
    under each voice what belongs to it: a waltz on the piano for IDLE's verse,
    for YIELD the first beats it leaves out, for SPIN its own wheel on the harp,
    which stops dead with it, for HALT the cello and snow; in the chorus all of
    it, softly; under the close almost nothing, for the four are the choir."""
    import song
    import speech
    p = Piece(SONG, song.BEAT_MS, on=0xFF, duck=0, fade_ms=400)
    bars = song.BARS + 3
    voices, piano, pluck, high, low, pad, hums = (p.track(bars, None) for _ in range(7))
    for beat, number, who, half in song.events():
        # Alone each sings out; together they hold back, IDLE least.
        together = beat >= (song.CHORUS - 1) * BEATS - 1
        loud = 230 if not together else (200 if who == IDLE else 150)
        voices.notes.append((int((beat * p.beat - speech.SING_LEAD) / BLOCK_MS), 1, SING + who, number & 255, loud,
                             number >> 8, 129 if half else 128))

    def chord(bar):
        """Root and pitch classes of a bar of the song."""
        return tune.chord(song.CHORDS[bar - 1])

    def at(bar, beat=1.0):
        """Milliseconds from the song's beginning to a beat of a bar (both counted from 1)."""
        return ((bar - 1) * BEATS + beat - 1) * p.beat

    last = None
    for bar in range(1, song.BARS + 1):
        root, pcs = chord(bar)
        notes = voicing(pcs, 57, 70, last)
        last = notes
        bass = 41 + (root - 41) % 12
        if bar < song.VERSE:
            # The way in: a choir, and the harp going up the chord.
            for n in notes:
                pad.play(PAD, at(bar), BEATS * p.beat, n - 12, p.about(40 + 6 * bar))
            for k, n in enumerate(notes + [notes[0] + 12, notes[1] + 12, notes[0] + 12]):
                pluck.play(HARP, at(bar, 1 + k * 0.5), p.beat, n, p.about(36))
        elif bar < song.YIELDS:
            # IDLE's verse: a waltz.
            low.play(BASS, at(bar), p.beat * 1.6, bass - 12 if bass > 45 else bass, p.about(48))
            for beat in (2, 3):
                for n in notes:
                    piano.play(PIANO, at(bar, beat) + p.rng.uniform(0, 12), p.beat * 0.8, n, p.about(26))
            if bar >= song.YIELDS - 2:
                # YIELD's first answers, on the celesta, where the verse ends.
                for beat, n in ((2, 77), (3, 81)) if bar == song.YIELDS - 2 else ((2, 75), (3, 72)):
                    high.play(CELESTA, at(bar, beat), p.beat * 0.8, n, p.about(40))
        elif bar < song.SPINS:
            # YIELD alone: only the first beat that it leaves out, and not where it takes it.
            if bar != song.YIELDS + 14:
                low.play(PIZZ, at(bar), p.beat * 0.9, bass - 12, p.about(46))
                pad.play(WARM, at(bar), BEATS * p.beat * 0.95, bass, p.about(26))
            if bar >= song.SPINS - 2:
                for k, (t, b, x) in enumerate(tune.in_bars(T_SPIN, [14 + bar - (song.SPINS - 2)])):
                    pluck.play(HARP, at(bar) + (t % BEATS) * p.beat, p.beat * 0.45, x, p.about(30))
        elif bar < song.HALTS:
            s = bar - song.SPINS          # bar of SPIN's part
            if bar < song.SPINS + 8 or (bar == song.SPINS + 8):
                for t, b, x in tune.in_bars(T_SPIN, [s % BARS]):
                    if bar == song.SPINS + 8 and t % BEATS >= 1.0:
                        break
                    pluck.play(HARP, at(bar) + (t % BEATS) * p.beat, p.beat * 0.45, x, p.about(30 if t % BEATS else 36))
                if bar < song.SPINS + 8:
                    low.play(BASS, at(bar), p.beat * 1.2, bass - 12 if bass > 45 else bass, p.about(42))
            elif bar == song.SPINS + 10:
                high.play(GLASS, at(bar), p.beat * 6, 69, p.about(36))
            elif bar >= song.SPINS + 12:
                # The wheel again, at half the speed, because it likes to.
                k = (bar - song.SPINS - 12) * 2
                for t, b, x in tune.in_bars(T_SPIN, [12 + k // 2]):
                    if (t % BEATS) * 2 < BEATS:
                        pluck.play(HARP, at(bar) + (t % BEATS) * 2 * p.beat, p.beat * 0.9, x, p.about(32))
                pad.play(PAD, at(bar), BEATS * p.beat, notes[0] - 12, p.about(36))
        elif bar < song.CHORUS:
            s = bar - song.HALTS
            if s < 12:
                for t, b, x in tune.in_bars(T_HALT, [s]):
                    low.play(CELLO, at(bar), b * p.beat, x + 12, p.about(42))
            for k, n in enumerate(notes[1:]):
                pad.play(AIR, at(bar) + k * 300, BEATS * p.beat, n, p.about(32))
            if p.rng.random() < 0.6:
                high.play(FLAKE, at(bar, 1 + p.rng.uniform(0, 2)), 400, p.rng.choice(tune.chord_notes(s, 84, 96)), p.about(26, 0.3))
            if s >= 12:
                for t, b, x in tune.in_bars(T_HALT, [s]):
                    hums.play(HUM + HALT, at(bar), b * p.beat, x, p.about(80))
        elif bar < song.CLOSE:
            s = bar - song.CHORUS
            piano.play(PIANO, at(bar), p.beat * 2.5, notes[0], p.about(34))
            for n in notes[1:]:
                piano.play(PIANO, at(bar) + p.rng.uniform(4, 20), p.beat * 2.5, n, p.about(30))
            low.play(BASS, at(bar), p.beat * 1.4, bass - 12 if bass > 45 else bass, p.about(56))
            for t, b, x in tune.in_bars(T_SPIN, [s]):
                pluck.play(HARP, at(bar) + (t % BEATS) * p.beat, p.beat * 0.45, x, p.about(28))
                hums.play(HUM + SPIN, at(bar) + (t % BEATS) * p.beat, b * p.beat, x - 12, p.about(60))
            for t, b, x in tune.in_bars(T_YIELD, [s]):
                high.play(CELESTA, at(bar) + (t % BEATS) * p.beat, p.beat * 0.8, x, p.about(30))
            for t, b, x in tune.in_bars(T_HALT, [s]):
                low.play(CELLO, at(bar), b * p.beat, x + 12, p.about(42))
        elif bar < song.OUTRO:
            # The close: the four are the choir; under them only the root on the
            # cello, and the top of the chord, high, held.
            low.play(CELLO, at(bar), BEATS * p.beat, bass, p.about(50))
            if bar % 2 == song.CLOSE % 2:
                pad.play(AIR, at(bar), 2 * BEATS * p.beat, notes[-1] + 12, p.about(40))
        else:
            for n in notes:
                pad.play(PAD, at(bar), BEATS * p.beat * (2.4 if bar == song.BARS else 1.0), n - 12, p.about(52 - 6 * (bar - song.OUTRO)))
    # The last word: the chord of F going up, on the bell.
    end = at(song.OUTRO + 2)
    for k, n in enumerate((65, 69, 72, 77, 81, 84, 89)):
        high.play(BELL, end + k * (260 + 40 * k), 4000, n, p.about(64 - 5 * k))
    return p


# ---- For the trailer -----------------------------------------------------------------
# Moments of the trailer, which is made outside of this repository, in seconds.
# Round 1 of the tune runs from IDLE's upbeat to the hush; round 2 begins at
# its fifth bar and keeps a beat of exactly a second, so that its phrases begin
# on the cuts to the station (bar 5), to the doubles (bar 9) and to the title
# (bar 15, where the last note would come in time; it is held back instead).
TRAILER_UPBEAT = 6.0                 # IDLE hums the tune's first note: the knitting
TRAILER_YIELD = 24.0                 # bar 8 of round 1, the first cut to the hotel
TRAILER_SPIN = 36.0                  # bar 13: the wheel
TRAILER_HUSH = 45.0                  # bar 16, third beat: the wheel stops, and all music with it
TRAILER_HALT = 48.0                  # round 2 at bar 5: the station
TRAILER_HUM = 60.0                   # bar 9: the four hum, without instruments
TRAILER_ALL = 72.0                   # bar 13: everybody
TRAILER_BREAK = 77.35                # bar 14's leading note is let go early, as the picture begins to fade (frame 4641)
TRAILER_TITLE = 79.033               # the last note, the frame (4742) in which the title's halves meet
TRAILER_HELD = 4.5                   # s it is held


def trailer_time(round_, beat):
    """The second of the film at which a beat of round 1 or 2 of the tune falls
    (beat 0 is the first of bar 1): between the moments above the beat is even,
    so the tempo moves by at most 2 % in round 1 and is a second in round 2."""
    if round_ == 1:
        anchors = [(-1, TRAILER_UPBEAT), (21, TRAILER_YIELD), (36, TRAILER_SPIN), (47, TRAILER_HUSH)]
    else:
        anchors = [(12, TRAILER_HALT), (24, TRAILER_HUM)]
    k = 0
    while k + 2 < len(anchors) and beat > anchors[k + 1][0]:
        k += 1
    (b0, t0), (b1, t1) = anchors[k], anchors[k + 1]
    return t0 + (beat - b0) * (t1 - t0) / (b1 - b0)


def trailer():
    """The tune of the four gathering for the trailer (tools/trailer.py); the
    game does not play it. Layers 0..3 are IDLE's, YIELD's, SPIN's and HALT's
    instruments, 4..7 the four humming; each holds notes only where its part
    is heard, so all eight are on from the beginning, and the film renders each
    alone to place it. IDLE hums the first note and the piano goes on alone;
    YIELD joins on the cut to the hotel, SPIN on the cut to the wheel; at the
    hush everything stops dead. Round 2 begins in the station with HALT, while
    SPIN, whose wheel has stopped, stays silent; on the cut to the doubles the
    instruments give way to the four humming, and from bar 13 all play. The
    leading note of bar 14 is let go before its time, and after a silence the
    last note comes alone on the title: F, hummed by all four (C for SPIN),
    under celesta and glass."""
    p = Piece(TRAILER, 1000.0, on=0xFF, fade_ms=BLOCK_MS, duck=0, lead_ms=0.0)
    end = (TRAILER_TITLE + TRAILER_HELD + 4.0) * 1000.0
    tracks = []
    for _ in range(8):
        t = p.track(1)
        t.ms, t.again, t.grid = end, -1, None
        tracks.append(t)

    def dynamics(round_, beat):
        """How loud the music is at a beat, against its usual loudness: it
        grows through round 1, is still in the station and grows to the end."""
        if round_ == 1:
            return 0.86 if beat < 21 else 0.95 if beat < 36 else 1.0
        if beat < 24:
            return 0.8
        if beat < 36:
            return 0.96
        return 1.0 + 0.12 * min(1.0, (beat - 36) / 3.0)

    def lay(track, part, sound, up, loud, round_, beats, hold=0.95):
        """The notes of a part that begin within the beats [first, last) of a
        round, moved up by `up` and timed by trailer_time; a note still sounding
        when the round ends is cut there."""
        stop = TRAILER_HUSH if round_ == 1 else TRAILER_BREAK
        first, last = beats
        for beat, length, pitch in part:
            if not first <= beat < last:
                continue
            at = trailer_time(round_, beat)
            if at >= stop - 0.01:
                continue
            ms = min((trailer_time(round_, beat + length) - at) * hold, stop - at - 0.04) * 1000.0
            track.play(sound, at * 1000.0, ms, pitch + up, p.about(loud * dynamics(round_, beat), 0.05))

    piano, glass, harp, cello = tracks[:4]
    hums = tracks[4:]
    # Round 1: IDLE's first note hummed, then the piano; YIELD's glass from the
    # hotel on, a very small bell on the cut and a glass ping where the giant's
    # eyes appear; SPIN's harp from the wheel on.
    hums[IDLE].play(HUM + IDLE, TRAILER_UPBEAT * 1000.0, (trailer_time(1, 0) - TRAILER_UPBEAT) * 1150.0, 57, p.about(92, 0.0))
    lay(piano, T_IDLE, PIANO, 12, 100, 1, (0, 48))
    glass.play(BELL, TRAILER_YIELD * 1000.0, 2500.0, 89, p.about(66, 0.0))
    lay(glass, T_YIELD, GLASS, 12, 66, 1, (21, 48))
    glass.play(BELL, 34983.0, 2200.0, 93, p.about(54, 0.0))
    lay(harp, T_SPIN, HARP, -12, 50, 1, (36, 48))
    # Round 2: the station (bars 5..8) without SPIN, the four humming (9..12),
    # everybody (13..14).
    for beats in ((12, 24), (36, 42)):
        lay(piano, T_IDLE, PIANO, 12, 100, 2, beats)
        lay(glass, T_YIELD, GLASS, 12, 66, 2, beats)
        lay(cello, T_HALT, CELLO, 12, 74, 2, beats)
        lay(cello, T_HALT, BASS, 0, 60, 2, beats, hold=0.6)
    lay(harp, T_SPIN, HARP, -12, 50, 2, (36, 42))
    for who, part, up, loud, hold in ((IDLE, T_IDLE, 0, 104, 1.0), (YIELD, T_YIELD, -12, 96, 1.1),
                                      (SPIN, T_SPIN, -12, 84, 1.0), (HALT, T_HALT, 0, 110, 1.0)):
        lay(hums[who], part, HUM + who, up, loud, 2, (24, 42), hold)
    # The last note.
    title = TRAILER_TITLE * 1000.0
    held = TRAILER_HELD * 1000.0
    piano.play(CELESTA, title, held, 77, p.about(78, 0.0))
    piano.play(GLASS, title, held, 65, p.about(56, 0.0))
    for who, note in ((IDLE, 53), (YIELD, 65), (SPIN, 60), (HALT, 41)):
        hums[who].play(HUM + who, title, held, note, p.about(108, 0.0))
    return p


def write(pieces, song_base, path=None):
    """Write data/music.dat (or path): the table of pieces and their layers, then all notes."""
    table = {}
    notes = b""
    first = 0
    for p in pieces:
        entry = []
        for t in p.tracks:
            t.notes.sort()
            blocks = int(t.ms / BLOCK_MS)
            again = -1 if t.again < 0 else int(t.again / BLOCK_MS)
            for n in t.notes:
                notes += struct.pack("<iHBBBBBB", *n, 0)
            entry.append((first, len(t.notes), blocks, again))
            first += len(t.notes)
        table[p.number] = (p.on, int(p.fade / BLOCK_MS), len(p.tracks), p.duck, int(p.lead / BLOCK_MS), entry)
        print("piece %2d: %d layers of %s s, %d notes" % (p.number, len(p.tracks), "/".join("%.0f" % (t.ms / 1000) for t in p.tracks),
                                                     sum(len(t.notes) for t in p.tracks)))
    if first > NOTE_MAX:
        sys.exit("gen_music: %d notes, but music.dat has room for %d (NOTE_MAX in score.h)" % (first, NOTE_MAX))
    head = struct.pack("<ii", MAGIC, song_base)
    for k in range(PIECES):
        on, fade, count, duck, lead, entry = table.get(k, (0, 0, 0, 0, 0, []))
        head += struct.pack("<iiiiiiii", on, fade, count, duck, lead, 0, 0, 0)
        for i in range(TRACKS):
            head += struct.pack("<iiii", *(entry[i] if i < len(entry) else (0, 0, 0, 0)))
    with open(path or os.path.join(HERE, "..", "data", "music.dat"), "wb") as f:
        f.write(head + notes)
    print(len(head + notes), "bytes")


def song_base():
    """The number of the song's first recording: as many as there are lines of
    the script in data/voice.dat, which gen_voice.py writes first (it leaves out
    lines of regions that do not exist yet, so the script's own count can be
    more)."""
    with open(os.path.join(HERE, "..", "data", "voice.dat"), "rb") as f:
        magic, count, lines, hums = struct.unpack("<iiii", f.read(16))
    if magic != 0x32434F56:
        sys.exit("gen_music: data/voice.dat is not one that gen_voice.py wrote; run it first")
    return lines


def main():
    """Compose every piece and write them."""
    pieces = [title(), prologue(), hub(), hotel(), wheel(), station(), bridge(), kernel(),
              climax_yield(), climax_spin(), climax_halt(), desk(), song_piece(), after(), trailer()]
    write(pieces, song_base())


if __name__ == "__main__":
    main()
