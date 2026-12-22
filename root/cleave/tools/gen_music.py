"""Compose the music and write data/music.dat (see score.h).

    python3 tools/gen_music.py

All of it is made of one tune, that of the song at the end (tools/song.py): the
title plays it, the chambers have crumbs of it, and in the last scene somebody
sings it. Notes are written with the names of song.py and in milliseconds.
"""
import os
import random
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import script
import song
import speech

MAGIC = 0x4953554D                   # "MUSI"
PIECES = 16
BLOCK_MS = 4
BELL, GLASS, PAD, WARM, BASS, PLUCK, PULSE, AIR = range(8)
SING = 200


class Piece:
    """A list of notes; times in ms from its beginning."""

    def __init__(self, number, seconds, again=0):
        self.number, self.ms, self.again = number, seconds * 1000.0, again
        self.notes = []
        self.rng = random.Random(1000 + number)

    def play(self, sound, at, ms, pitch, loud, shift=0.0):
        """One note; pitch in semitones, may have a fraction."""
        if at < 0 or at >= self.ms:
            return
        whole = int(round(pitch))
        shift = int(round((pitch - whole + shift) * 64)) + 128
        self.notes.append((int(at / BLOCK_MS), max(1, int(ms / BLOCK_MS)), sound, whole, max(1, min(255, int(loud))), shift))

    def chord(self, sound, at, ms, pitches, loud, spread=0):
        for k, p in enumerate(pitches):
            self.play(sound, at + k * spread, ms - k * spread, p, loud)

    def about(self, loud, by=0.12):
        """The same loudness as a hand would do it."""
        return loud * (1 + self.rng.uniform(-by, by))


def voicing(classes, low, high, last=None):
    """The chord as three or four notes between low and high, near the last."""
    best = None
    for start in range(low, high):
        if start % 12 not in classes:
            continue
        notes = [start]
        n = start
        while len(notes) < min(len(classes), 4):
            n += 1
            if n % 12 in classes and n % 12 not in [m % 12 for m in notes]:
                notes.append(n)
        if notes[-1] > high:
            continue
        cost = sum(abs(a - b) for a, b in zip(notes, last)) if last else abs(sum(notes) / len(notes) - (low + high) / 2)
        if best is None or cost < best[0]:
            best = (cost, notes)
    return best[1]


def root_of(classes, low):
    n = low
    while n % 12 != classes[0]:
        n += 1
    return n


def tune(piece, sound, line, at, beat_ms, up_by, loud, hold=1.0, every=1):
    """Play a line of the song on an instrument; at is its first full bar."""
    words, up = song.syllables(line)
    t = at - (beat_ms if up else 0)
    k = 0
    for _, notes in words:
        for pitch, beats in notes:
            if k % every == 0:
                piece.play(sound, t, beats * beat_ms * hold, pitch + up_by, piece.about(loud * (1.0 if beats > 1 else 0.82)))
            t += beats * beat_ms
            k += 1


# ---- The song -----------------------------------------------------------
def the_song():
    beat = song.BEAT_MS
    bar = 3 * beat
    p = Piece(9, (song.BARS * bar + 9000) / 1000.0, -1)
    pad = None
    for part in sorted(song.CHORDS):
        chords = song.CHORDS[part].split()
        for k in range(len(chords)):
            b = part + k
            t = b * bar
            classes = song.chord_at(b * 3)
            pad = voicing(classes, 53, 69, pad)
            root = root_of(classes, 36)
            quiet = part in (song.OUTRO, song.LAST)
            chorus = part in (song.CHORUS1, song.CHORUS2)
            if part == song.INTRO:
                if k >= 4:
                    p.chord(PAD, t, bar * 0.98, pad, 46 + 8 * (k - 4))
                p.play(BASS, t, bar * 0.8, root, 90)
                continue
            if part == song.LAST:
                if k == 7:
                    continue
                p.chord(PAD, t, bar * (2.4 if k == 6 else 0.98), pad, 74 - 6 * k)
                if k % 2 == 0:
                    p.play(BASS, t, bar * 1.6, root, 86)
                continue
            p.chord(PAD, t, bar * 0.98, pad, {song.VERSE1: 62, song.BETWEEN: 66, song.VERSE2: 70, song.OUTRO: 66}.get(part, 92))
            p.play(BASS, t, beat * (2.2 if quiet else 1.4), root, 104 if quiet else 138)
            if quiet:
                # Sparse, and it hesitates.
                p.play(BELL, t + beat * 2, bar, pad[-1] + 12, 60)
                continue
            # The other two beats of a waltz.
            for beat_no in (1, 2):
                for n in pad[-2:]:
                    p.play(PLUCK, t + beat_no * beat + p.rng.uniform(0, 9), beat * 0.6, n + 12, p.about(66 if chorus else 74))
            if chorus:
                # A ripple of quavers over everything.
                ladder = pad + [n + 12 for n in pad]
                for q in range(6):
                    n = ladder[(q if q < 4 else 6 - q) + (b & 1)] + 12
                    p.play(GLASS, t + q * beat / 2, beat * 0.5, n, p.about(64 if part == song.CHORUS1 else 84))
                if part == song.CHORUS2:
                    p.play(WARM, t, bar * 0.98, root + 12, 110)
                    p.play(BASS, t + 2 * beat, beat * 0.8, root + 12, 90)
                    if k % 2 == 0:
                        p.play(AIR, t, bar * 1.9, pad[-1] + 24, 80)
            elif part == song.VERSE2 and k % 4 == 3:
                # An answer where the voice takes a breath.
                for q, n in enumerate((pad[0], pad[1], pad[2], pad[0] + 12)):
                    p.play(BELL, t + beat * (0.5 + q * 0.5), beat * 2, n + 12, 78 - 6 * q)
    # The music box begins with the tune, plays between the verses, and has
    # the last word.
    tune(p, PLUCK, song.SONG[0][1], song.INTRO * bar, beat, 24, 150)
    tune(p, PLUCK, song.SONG[3][1], (song.INTRO + 4) * bar, beat, 24, 150)
    tune(p, PLUCK, song.SONG[6][1], song.BETWEEN * bar, beat, 24, 150)
    tune(p, PLUCK, song.SONG[0][1], song.LAST * bar, beat * 1.06, 24, 130)
    end = (song.LAST + 6) * bar
    for k, n in enumerate((60, 64, 67, 72, 76, 79, 84)):
        p.play(BELL, end + k * (260 + 40 * k), 4000, n + song.TRANSPOSE + 12, 120 - 8 * k)
    # And the voices.
    order = [(k, 0) for k in range(len(song.SONG))] + [(k, v) for k in sorted(song.JOIN) for v in range(1, song.JOIN[k] + 1)]
    for number, (k, v) in enumerate(order):
        b, notes, _ = song.SONG[k]
        at = song.start_ms(b, notes.startswith("^")) - speech.SING_LEAD
        p.play(SING + v, at, 4, number, 255)
    return p


# ---- The title ----------------------------------------------------------
def the_title():
    beat = 560.0
    bar = 3 * beat
    plan = [("I", 4), (0, 4), (1, 4), ("r", 2), (6, 4), (7, 4), ("r", 4), (2, 4), (3, 4), ("r", 2), (4, 4), (5, 4), ("r", 4)]
    bars = sum(n for _, n in plan)
    p = Piece(1, bars * bar / 1000.0)
    rest = ["F", "Fm", "C", "C"]
    pad = None
    b = 0
    for what, n in plan:
        for k in range(n):
            if isinstance(what, int):
                at = song.SONG[what][0]
                classes = song.chord_at((at + k) * 3)
            else:
                name = (["C", "Am", "F", "G"] if what == "I" else rest)[k]
                classes = [(song.NAMES[name[0]] + q + song.TRANSPOSE) % 12 for q in song.QUALITY[name[1:]]]
            pad = voicing(classes, 53, 69, pad)
            t = (b + k) * bar
            p.chord(PAD, t, bar * 0.99, pad, 84)
            p.play(WARM, t, bar * 0.99, root_of(classes, 41), 92)
            if k % 2 == 0:
                p.play(AIR, t + beat, bar * 1.4, pad[p.rng.randrange(3)] + 24, 60)
            # Drops of light.
            for q in range(3):
                if p.rng.random() < (0.30 if isinstance(what, int) else 0.55):
                    p.play(GLASS, t + (q + p.rng.choice((0, 0.5))) * beat, beat, p.rng.choice(pad) + 24, p.about(54))
        if isinstance(what, int):
            tune(p, BELL, song.SONG[what][1], b * bar, beat, 12, 150, 1.6)
        b += n
    return p


# ---- The chambers -------------------------------------------------------
def classes_of(name):
    """Pitch classes of a chord named as in the song's key."""
    kind = {"": (0, 4, 7), "m": (0, 3, 7), "9": (0, 4, 7, 14), "m9": (0, 3, 7, 14), "M7": (0, 4, 7, 11), "m7": (0, 3, 7, 10), "s": (0, 5, 7), "2": (0, 2, 7)}
    root = song.NAMES[name[0]]
    rest = name[1:]
    if rest.startswith("b"):
        root, rest = root - 1, rest[1:]
    return [(root + k + song.TRANSPOSE) % 12 for k in kind[rest]]


MOTIF = [(55, 1), (60, 2), (62, 1), (64, 2), (60, 1)]        # "I left a light on"


def awake():
    """Chambers 0 to 2: large, empty, kind."""
    p = Piece(2, 96)
    chords = ["C9", "Am9", "FM7", "G2", "C9", "Em7", "FM7", "Fm"]
    each = 12000.0
    pad = None
    for k, name in enumerate(chords):
        t = k * each
        classes = classes_of(name)
        pad = voicing(classes, 50, 70, pad)
        p.chord(PAD, t, each * 0.96, pad, 78, spread=350)
        p.play(WARM, t, each * 0.98, root_of(classes, 36), 96)
        at = t + p.rng.uniform(900, 2500)
        while at < t + each - 1500:
            p.play(p.rng.choice((BELL, BELL, GLASS)), at, 3000, p.rng.choice(pad) + 24, p.about(74, 0.3))
            at += p.rng.choice((1500, 2250, 3000, 3750))
        if k in (2, 6):
            at = t + 3000
            for n, beats in MOTIF[: 5 if k == 6 else 4]:
                p.play(BELL, at, 3000, n + song.TRANSPOSE + 24, 104)
                at += beats * 640
        if k % 2:
            p.play(AIR, t + 4000, 6000, pad[-1] + 12, 70)
    return p


def two_ends():
    """Chambers 3 to 5: whatever goes in on one side comes out on the other,
    upside down."""
    p = Piece(3, 86.4)
    beat = 450.0
    chords = ["Am7", "FM7", "C9", "G", "Am7", "Dm7", "FM7", "Es"]
    pad = None
    for k in range(16):
        name = chords[k % 8]
        t = k * 12 * beat
        classes = classes_of(name)
        pad = voicing(classes, 50, 68, pad)
        p.chord(PAD, t, 11.8 * beat, pad, 64, spread=120)
        p.play(WARM, t, 11.8 * beat, root_of(classes, 36), 92)
        ladder = [n + 12 for n in pad] + [n + 24 for n in pad]
        shape = [p.rng.randrange(len(ladder)) for _ in range(3)]
        for half in range(2):
            for q, s in enumerate(shape):
                at = t + (half * 6 + q) * beat
                p.play(GLASS, at, 900, ladder[s], p.about(94))
                # The other end answers, mirrored.
                p.play(PLUCK, at + 3 * beat, 900, ladder[len(ladder) - 1 - s] - 12, p.about(84))
        if k % 4 == 3:
            at = t + 6 * beat
            for n, beats in MOTIF[:4]:
                p.play(BELL, at, 2500, n + song.TRANSPOSE + 24, 90)
                at += beats * beat
        if k % 2 == 0:
            p.play(BASS, t, 4 * beat, root_of(classes, 36), 96)
    return p


def interrupts():
    """Chambers 6 to 8: something keeps the time."""
    beat = 500.0
    p = Piece(4, 96)
    chords = ["Am7", "Am7", "FM7", "G2", "Am7", "Em7", "FM7", "Es"]
    pad = None
    for k in range(24):
        name = chords[k % 8]
        t = k * 8 * beat
        classes = classes_of(name)
        pad = voicing(classes, 50, 67, pad)
        root = root_of(classes, 36)
        p.chord(PAD, t, 7.8 * beat, pad, 60)
        for q in range(8):
            p.play(PULSE, t + q * beat, 200, root, 120 if q % 4 == 0 else 74)
        for q in (0, 3, 6):
            p.play(BASS, t + q * beat, beat * 1.5, root + (12 if q == 6 else 0), p.about(100))
        run = [pad[0], pad[2], pad[1], pad[-1]]
        if k >= 4:
            for q in range(16):
                if (q * 5 + k) % 8 < (3 if k < 12 else 5):
                    p.play(GLASS, t + q * beat / 2, 400, run[q % 4] + 24, p.about(62))
        if k % 8 in (6, 7):
            p.play(AIR, t, 7 * beat, pad[-1] + 24, 76)
        if k % 8 == 4:
            at = t + 2 * beat
            for n, beats in MOTIF:
                p.play(BELL, at, 2400, n + song.TRANSPOSE + 24, 92)
                at += beats * beat * 0.75
    return p


def deadlock():
    """Chambers 9 to 11: two patterns of five and seven beats that wait for
    each other."""
    beat = 420.0
    p = Piece(5, 5 * 7 * 6 * 0.42)
    fives = [64, 69, 71, 60, 67]
    sevens = [57, 64, 60, 62, 55, 59, 60]
    total = 5 * 7 * 6
    chords = ["Am9", "FM7", "Dm9", "Es", "Am9", "Fm"]
    pad = None
    for k, name in enumerate(chords):
        t = k * 35 * beat
        classes = classes_of(name)
        pad = voicing(classes, 48, 68, pad)
        p.chord(WARM, t, 34.5 * beat, pad[:3], 78, spread=600)
        p.play(BASS, t, 6 * beat, root_of(classes, 33), 110)
        p.play(AIR, t + 12 * beat, 16 * beat, pad[1] + 24, 62)
    for q in range(total):
        fade = 1.0 if q > 20 else q / 20.0
        flat = lambda n: n - 1 if n % 12 == 9 and q >= 175 else n       # A flat under the last chord
        if q % 5 in (0, 2, 3):
            p.play(BELL, q * beat, 1200, flat(fives[q % 5]) + song.TRANSPOSE + 12, p.about(40 + 40 * fade))
        if q % 7 in (0, 1, 4, 5):
            p.play(PLUCK, q * beat + beat / 2, 800, flat(sevens[q % 7]) + song.TRANSPOSE + 12, p.about(80))
        if q % 35 == 0:
            p.play(PULSE, q * beat, 300, 38, 150)
    return p


def corridor():
    """Chamber 12: the same four bars, for as long as anybody walks."""
    p = Piece(6, 9.6)
    for k, n in enumerate((55, 60, 62, 64)):
        p.play(BELL, 300 + k * 1200, 2600, n + song.TRANSPOSE + 24, 84)
        p.play(GLASS, 900 + k * 1200, 900, n + song.TRANSPOSE + 36, 40)
    p.chord(PAD, 0, 4700, voicing(classes_of("FM7"), 50, 68), 66)
    p.chord(PAD, 4800, 4700, voicing(classes_of("G2"), 50, 68), 66)
    p.play(WARM, 0, 9500, root_of(classes_of("G"), 36), 84)
    return p


def cavern():
    """Behind the loop: the tune, as if somebody hummed it for himself."""
    beat = 900.0
    bar = 3 * beat
    p = Piece(7, 32 * bar / 1000.0)
    pad = None
    for b in range(32):
        k = b % 16
        classes = song.chord_at((song.VERSE1 + k) * 3)
        pad = voicing(classes, 50, 68, pad)
        p.chord(PAD, b * bar, bar * 0.99, pad, 70)
        p.play(WARM, b * bar, bar * 0.99, root_of(classes, 36), 92)
        if b % 4 == 3:
            p.play(GLASS, b * bar + beat * 1.5, 1500, pad[-1] + 24, 62)
            p.play(GLASS, b * bar + beat * 2.0, 1500, pad[0] + 24, 54)
    for k in range(4):
        tune(p, AIR, song.SONG[k][1], k * 4 * bar, beat, 12, 150, 0.95)
        tune(p, BELL, song.SONG[k][1], (16 + k * 4) * bar, beat, 12, 80, 1.5, every=2)
    return p


def main():
    pieces = [the_title(), awake(), two_ends(), interrupts(), deadlock(), corridor(), cavern(), the_song()]
    table = {}
    notes = b""
    first = 0
    for p in pieces:
        p.notes.sort()
        blocks = int(p.ms / BLOCK_MS)
        if blocks > 65535:
            sys.exit("piece %d is too long" % p.number)
        for at, time, sound, pitch, loud, shift in p.notes:
            notes += struct.pack("<HHBBBB", at, min(time, 65535), sound, pitch, loud, shift)
        table[p.number] = (first, len(p.notes), blocks, p.again)
        first += len(p.notes)
        print("piece %d: %5.1f s, %d notes" % (p.number, p.ms / 1000, len(p.notes)))
    head = struct.pack("<ii", MAGIC, len(script.SCRIPT))
    for k in range(PIECES):
        head += struct.pack("<iiii", *table.get(k, (0, 0, 0, 0)))
    with open(os.path.join(HERE, "..", "data", "music.dat"), "wb") as f:
        f.write(head + notes)
    print(len(head + notes), "bytes")


if __name__ == "__main__":
    main()
