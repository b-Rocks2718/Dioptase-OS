#!/usr/bin/env python3
"""Write data/sound.dat: every instrument, piece, effect and loop of FIREDAMP
(bank.h describes the file).

    python3 tools/sound/bank.py

The parts are made by instruments.py, effects.py, cries.py, textures.py and
the pieces (music.all_pieces); this file has what they are made of
(Recording, Instrument, ...) and packs them. It prints what takes how much
room; all sound must stay below 10 MB together with data/voice.dat.
"""
import os
import struct
import sys

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
GAME = os.path.dirname(os.path.dirname(HERE))
sys.path.insert(0, HERE)

BLOCKS = 125                         # blocks of 8 ms a second
HALF_RATE = 12500
ROOM_RATE = 6250                     # the room runs at a quarter of the device's rate (mix.h)
ROOM_LINE = 2048
MAGIC = 0x32534446                   # "FDS2"
SUNG = 255
MUSICS = 17
STINGS = 5
SFXS = 76
CRACKLE = 76
LOOPS = 10
EFFECT_WARN = 1
EFFECT_CLEAR = 2
EFFECT_READY = 4                     # bank.h: read in before the first block; laid first
EFFECT_CROWD = 8                     # steps back when it comes again and again (synth_play)
EFFECT_STAY = 16                     # does not step back while Marl speaks
EFFECT_BIG = 32                      # the loops make room for it a moment
EFFECT_STEEP = 64                    # loudness as the square of loud


class Recording:
    """Samples in -1..1 (scaled to full 8 bits when packed) made at `rate`,
    which sound at MIDI note `note` (a float) when played at that rate; loop:
    the sample where they go on after the last, or None."""

    def __init__(self, name, data, rate, note=60.0, loop=None):
        self.name = name
        self.data = np.asarray(data, float)
        self.rate = int(rate)
        self.note = float(note)
        self.loop = loop
        if loop is not None and not 0 <= loop < len(self.data):
            raise ValueError("%s: loop at %d is outside its %d samples" % (name, loop, len(self.data)))


class Instrument:
    """zones: (recording, highest note it plays). Times are seconds: attack to
    full loudness, decay and release as the time to fall by 60 dB (None: it
    does not fall); sustain and level are fractions; vibrato is in cents at
    `speed` cycles a second."""

    def __init__(self, name, zones, attack=0.0, decay=None, sustain=1.0, release=0.3, level=0.5,
                 smooth=True, vibrato=0.0, speed=5.0):
        self.name = name
        self.zones = zones
        self.attack, self.decay, self.sustain, self.release = attack, decay, sustain, release
        self.level, self.smooth, self.vibrato, self.speed = level, smooth, vibrato, speed


class Event:
    """A note: at and time in seconds from the start of the piece; loud 0..1."""

    def __init__(self, at, time, instrument, pitch, loud, layer=0, detune=0):
        self.at, self.time, self.instrument = at, time, instrument
        self.pitch, self.loud, self.layer, self.detune = pitch, loud, layer, detune


class Piece:
    """Music or a sting. layers: (near, far, from) for each of 4, gains 0..1 at
    danger 0 and 1, and the danger below which the layer is silent (0: never).
    room: (delays in ms, seconds the echo takes to fall by 60 dB, treble kept
    each time round 0..1, loudness of the echo 0..1)."""

    def __init__(self, name, events, length, again=None, level=0.5, key=0,
                 layers=((1, 1, 0), (1, 1, 0), (1, 1, 0), (1, 1, 0)), room=((97, 131, 163, 211), 1.2, 0.6, 0.25)):
        self.name, self.events, self.length, self.again = name, events, length, again
        self.level, self.key, self.layers, self.room = level, key, layers, room


class Effect:
    """recordings: alike; level 0..1 at loud 256; spread in cents; wobble a
    fraction of the loudness."""

    def __init__(self, name, recordings, level=0.5, spread=0, wobble=0.0, flags=0, smooth=True, room=False):
        self.name, self.recordings, self.level, self.spread = name, recordings, level, spread
        self.wobble, self.flags, self.smooth, self.room = wobble, flags, smooth, room


class Texture:
    """A loop. grain and fade in seconds (grain 0: round and round); glide:
    seconds it takes to follow nearness; bend in cents at full nearness."""

    def __init__(self, name, recording, more=None, level=0.5, grain=0.0, fade=0.1, glide=0.25,
                 bend=0, room=False, smooth=True):
        self.name, self.recording, self.more, self.level = name, recording, more, level
        self.grain, self.fade, self.glide, self.bend, self.room, self.smooth = grain, fade, glide, bend, room, smooth


def blocks(seconds):
    """Seconds as a whole number of blocks of the synthesizer."""
    return int(round(seconds * BLOCKS))


def factor(t60):
    """What is left after a block of something that falls 60 dB in t60 s,
    with 16 fraction bits."""
    if t60 is None or t60 <= 0:
        return 65536 if t60 is None else 0
    return int(round(65536 * 10 ** (-3.0 / (t60 * BLOCKS))))


def eight_bits(data):
    """Samples as bytes with 128 for silence, the loudest at +-127."""
    p = np.max(np.abs(data)) if len(data) else 0
    x = data / p if p > 0 else data
    # A little noise before rounding: the error is then noise, not distortion.
    rng = np.random.default_rng(len(data))
    d = (rng.random(len(x)) - rng.random(len(x))) * 0.5
    q = np.clip(np.round(x * 126.5 + d), -127, 127).astype(int) + 128
    return q.astype(np.uint8)


class Bank:
    """What goes into data/sound.dat, every recording and instrument once,
    numbered in the order they were first asked for."""

    def __init__(self):
        self.recordings = []
        self.index = {}
        self.instruments = []
        self.instrument_index = {}

    def recording(self, rec):
        """The number of a recording in the bank, adding it the first time."""
        if id(rec) not in self.index:
            self.index[id(rec)] = len(self.recordings)
            self.recordings.append(rec)
        return self.index[id(rec)]

    def instrument(self, ins):
        """The number of an instrument in the bank, adding it and its
        recordings the first time."""
        if ins.name not in self.instrument_index:
            for rec, _ in ins.zones:
                self.recording(rec)
            self.instrument_index[ins.name] = len(self.instruments)
            self.instruments.append(ins)
        return self.instrument_index[ins.name]


def pack(pieces, effects, textures, path):
    """pieces: MUSICS + STINGS Pieces (or None for silence); effects: SFXS + 1
    Effects (or None); textures: LOOPS Textures."""
    bank = Bank()
    # Recordings of effects and loops lie together: first those of the effects
    # that must sound at once (EFFECT_READY), so that synth_ready touches few
    # pages to bring them all in, then the other effects in order, then loops.
    effect_rows = [None] * len(effects)
    order = sorted(range(len(effects)), key=lambda i: not (effects[i] and effects[i].flags & EFFECT_READY))
    for i in order:
        e = effects[i]
        if e is None:
            effect_rows[i] = (0, 0, 0, 0, 0, 0, 1, 0)
            continue
        first = len(bank.recordings)
        for r in e.recordings:
            if id(r) in bank.index:
                raise ValueError("%s: a recording of an effect may not be used twice" % e.name)
            bank.recording(r)
        effect_rows[i] = (first, len(e.recordings), int(round(e.level * 4096)), int(round(e.spread * 256 / 100)),
                          int(round(e.wobble * 256)), e.flags, int(e.smooth), int(e.room))
    texture_rows = []
    for t in textures:
        r = bank.recording(t.recording)
        m = bank.recording(t.more) if t.more is not None else -1
        for rec in (t.recording, t.more):
            if rec is not None and rec.loop != 0:
                raise ValueError("%s: a loop's recording has to go round from its end to its beginning" % t.name)
        glide = max(1, int(round(256 * (1 - np.exp(-1.0 / max(t.glide * BLOCKS, 1))))))
        texture_rows.append((r, m, int(round(t.level * 4096)), blocks(t.grain), max(1, blocks(t.fade)), glide,
                             int(round(t.bend * 256 / 100)), int(t.room), int(t.smooth)))
    piece_rows = []
    events = []
    for p in pieces:
        first = len(events)
        if p is None:
            piece_rows.append((first, 0, 1, -1, 0, 0) + (0,) * 12 + (0, 0, 0, 0, 0, 32768, 0))
            continue
        evs = sorted(p.events, key=lambda e: (e.at, e.pitch))
        for e in evs:
            if e.instrument == SUNG:
                ins = SUNG
            else:
                ins = bank.instrument(e.instrument)
            loud = int(round(np.clip(e.loud, 0, 1) * 255))
            if loud < 1:
                continue
            tune = int(round(e.detune * 32 / 100)) & 63
            at = blocks(e.at)
            if at > 65535 or blocks(e.time) > 65535:
                raise ValueError("%s: a note at %.1f s is beyond what a piece can hold" % (p.name, e.at))
            events.append((at, max(1, blocks(e.time)), ins, int(e.pitch), loud, (e.layer & 3) | tune << 2))
        near = [int(round(l[0] * 256)) for l in p.layers]
        far = [int(round(l[1] * 256)) for l in p.layers]
        frm = [int(round(l[2] * 256)) for l in p.layers]
        delays, t60, keep, wet = p.room
        d = [int(round(ms * ROOM_RATE / 1000)) for ms in delays]
        if not all(1 <= x < ROOM_LINE for x in d):
            raise ValueError("%s: room delays %s ms must lie within 1..%d samples at %d a second, not %s"
                             % (p.name, delays, ROOM_LINE - 1, ROOM_RATE, d))
        mean = sum(d) / 4.0
        # The four lines are mixed by a matrix that doubles; half of it goes round.
        gain = int(round(32768 * 10 ** (-3.0 * mean / (t60 * ROOM_RATE)))) if t60 > 0 else 0
        # `keep` is said for a room at the half rate; at a quarter of the device's
        # rate the low-pass must take two of those steps in one: 1 - (1 - keep)^2
        # leaves the treble that a pole twice as far gives.
        keep = 1 - (1 - keep) ** 2
        again = blocks(p.again) if p.again is not None else -1
        piece_rows.append((first, len(events) - first, blocks(p.length), again, int(round(p.level * 4096)), p.key)
                          + tuple(near) + tuple(far) + tuple(frm) + tuple(d)
                          + (gain, int(round(keep * 32767)), int(round(wet * 32768))))
    instrument_rows = []
    for ins in bank.instruments:
        recs = [bank.recording(r) for r, _ in ins.zones] + [-1] * (3 - len(ins.zones))
        tops = [top for _, top in ins.zones] + [127] * (3 - len(ins.zones))
        instrument_rows.append(tuple(recs) + tuple(tops) + (
            blocks(ins.attack), factor(ins.decay), int(round(ins.sustain * 65536)), factor(ins.release),
            int(round(ins.level * 4096)), int(ins.smooth), int(round(ins.vibrato * 256 / 100)),
            int(round(ins.speed * 65536 / BLOCKS))))
    # The file.
    head = 13 * 4
    recording_at = head
    instrument_at = recording_at + 20 * len(bank.recordings)
    piece_at = instrument_at + 56 * len(instrument_rows)
    effect_at = piece_at + 100 * len(piece_rows)
    loop_at = effect_at + 32 * len(effect_rows)
    event_at = loop_at + 36 * len(texture_rows)
    data_at = event_at + 8 * len(events)
    blob = bytearray()
    recording_rows = []
    for r in bank.recordings:
        q = eight_bits(r.data)
        guard = q[r.loop:r.loop + 2] if r.loop is not None else np.array([128, 128], np.uint8)
        if len(guard) < 2:
            guard = np.concatenate([guard, q[r.loop:r.loop + 2 - len(guard)]])
        recording_rows.append((data_at + len(blob), len(q), r.loop if r.loop is not None else -1, r.rate,
                               int(round(r.note * 256))))
        blob += q.tobytes() + guard.tobytes()
    out = bytearray()
    out += struct.pack("<13i", MAGIC, len(bank.recordings), len(instrument_rows), len(piece_rows), len(effect_rows),
                       len(texture_rows), len(events), recording_at, instrument_at, piece_at, effect_at, loop_at, event_at)
    for row in recording_rows:
        out += struct.pack("<5i", *row)
    for row in instrument_rows:
        out += struct.pack("<14i", *row)
    for row in piece_rows:
        out += struct.pack("<25i", *row)
    for row in effect_rows:
        out += struct.pack("<8i", *row)
    for row in texture_rows:
        out += struct.pack("<9i", *row)
    for row in events:
        out += struct.pack("<HHBBBB", *row)
    assert len(out) == data_at
    out += blob
    with open(path, "wb") as f:
        f.write(out)
    return bank, len(out), len(events)


def report(bank, size, events, pieces, effects, textures):
    """What takes how much room."""
    def room(recs):
        """Bytes that recordings take in the file."""
        return sum(len(r.data) + 2 for r in recs)
    ins_recs = []
    for ins in bank.instruments:
        for r, _ in ins.zones:
            if r not in ins_recs:
                ins_recs.append(r)
    eff = [r for e in effects if e for r in e.recordings]
    tex = [r for t in textures for r in (t.recording, t.more) if r is not None]
    print("sound.dat: %d bytes: instruments %d (%d recordings), effects %d, loops %d, %d events (%d)"
          % (size, room(ins_recs), len(ins_recs), room(eff), room(tex), events, 8 * events))


def main():
    """Make every part of the bank and write data/sound.dat."""
    import instruments
    import effects
    import textures
    import music
    pieces = music.all_pieces()
    sfx = effects.all_effects()
    loops = textures.all_textures()
    if len(pieces) != MUSICS + STINGS or len(sfx) != SFXS + 1 or len(loops) != LOOPS:
        sys.exit("bank: expected %d pieces, %d effects and %d loops; have %d, %d and %d"
                 % (MUSICS + STINGS, SFXS + 1, LOOPS, len(pieces), len(sfx), len(loops)))
    path = os.path.join(GAME, "data", "sound.dat")
    bank, size, events = pack(pieces, sfx, loops, path)
    report(bank, size, events, pieces, sfx, loops)


if __name__ == "__main__":
    main()
