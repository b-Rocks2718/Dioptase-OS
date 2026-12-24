"""FIREDAMP's music: the pieces of sound.h, and the means to write them down.

A Score lays out notes in beats at a tempo. Lines are written as text:

    "D4/2 F4/1 | A4/2 G4/1"      notes with their length in beats
    "r/1"                        a rest
    "[D3 A3 F4]/3"               notes together
    "D4/2>"  "D4/2~"  "D4/2."    louder; held into the next; short

Bar lines are only for the eye. Pieces are in pieces_*.py; all_pieces() puts
them in the order of sound.h (bank.py).
"""
import re

import numpy as np

from bank import SUNG, Event, Piece

NAMES = {"C": 0, "D": 2, "E": 4, "F": 5, "G": 7, "A": 9, "B": 11}

# Rooms, by what they are: delays in ms, seconds to fall 60 dB, treble kept
# each time round, loudness of the echo.
HALL = ((97, 127, 151, 181), 2.4, 0.55, 0.30)
DAWN_HALL = ((97, 127, 151, 181), 2.6, 0.55, 0.36)   # wetter: Marl sings in it, not in front of it
GALLERY = ((53, 71, 89, 113), 1.6, 0.5, 0.26)
CHAMBER = ((37, 47, 59, 73), 0.9, 0.45, 0.20)
CISTERN = ((173, 211, 251, 293), 5.0, 0.7, 0.34)
VAULT = ((131, 167, 197, 241), 4.0, 0.8, 0.32)
FOUNDRY = ((61, 79, 101, 127), 1.4, 0.55, 0.24)
CATHEDRAL = ((211, 251, 281, 317), 7.0, 0.6, 0.38)
VOID = ((241, 271, 307, 323), 6.0, 0.25, 0.30)


def pitch(name):
    """A note's name as a MIDI number: "C4" is 60, "F#3" 54, "Bb2" 46."""
    m = re.fullmatch(r"([A-G])([#b]?)(-?\d)", name)
    if not m:
        raise ValueError("not a note: %r" % name)
    p = NAMES[m.group(1)] + (1 if m.group(2) == "#" else -1 if m.group(2) == "b" else 0)
    return p + 12 * (int(m.group(3)) + 1)


def parse(text):
    """A line: a list of (pitches, beats, mark)."""
    out = []
    for token in text.replace("|", " ").split():
        m = re.fullmatch(r"(\[[^\]]*\]|[A-Gr][#b]?-?\d?)/([0-9.]+)([>~.]*)", token)
        if not m:
            raise ValueError("cannot read %r" % token)
        head, beats, mark = m.group(1), float(m.group(2)), m.group(3)
        if head.startswith("["):
            ps = [pitch(p) for p in head[1:-1].split()]
        elif head == "r":
            ps = []
        else:
            ps = [pitch(head)]
        out.append((ps, beats, mark))
    return out


class Score:
    """Notes in beats at `bpm` beats a minute."""

    def __init__(self, bpm, seed=0):
        self.bpm = float(bpm)
        self.events = []
        self.rng = np.random.default_rng(seed)

    def sec(self, beat):
        """Seconds from the start at `beat`."""
        return beat * 60.0 / self.bpm

    def note(self, beat, beats, ins, p, loud=0.6, layer=0, hold=0.92, detune=0.0, loose=0.006):
        """A note `beats` long from `beat`; hold is how much of that it sounds."""
        at = self.sec(beat) + (self.rng.uniform(-loose, loose) if loose and beat > 0 else 0.0)
        loud = loud * (1 + self.rng.uniform(-0.06, 0.06))
        self.events.append(Event(max(0.0, at), self.sec(beats * hold), ins, p, loud, layer, detune))

    def line(self, beat, ins, text, loud=0.6, layer=0, hold=0.92, shift=0, loose=0.006):
        """Lay a line of text from `beat`; returns the beat after it."""
        for ps, beats, mark in parse(text):
            h = 1.0 if "~" in mark else 0.45 if "." in mark else hold
            v = loud * (1.25 if ">" in mark else 1.0)
            for p in ps:
                self.note(beat, beats, ins, p + shift, v, layer, h, loose=loose)
            beat += beats
        return beat

    def chords(self, beat, ins, voicings, beats, loud=0.5, layer=0, hold=0.97, shift=0, roll=0.0):
        """One chord of pitches per `beats`; roll spreads them like a harp."""
        for chord in voicings:
            for i, p in enumerate(chord):
                self.note(beat + roll * i, beats - roll * i, ins, p + shift, loud, layer, hold, loose=0.004)
            beat += beats
        return beat

    def sing(self, beat, throat, line, loud=0.8):
        """A line of voice.dat that throat 1..3 sings, from `beat`."""
        self.events.append(Event(self.sec(beat), 1.0, SUNG, line, loud, throat - 1))

    def piece(self, name, beats, again=None, **kw):
        """The piece: `beats` long, going on from beat `again` after its end."""
        return Piece(name, self.events, self.sec(beats), self.sec(again) if again is not None else None, **kw)


def chord(names):
    """Pitches of space-separated note names, such as "D3 A3 F4"."""
    return [pitch(n) for n in names.split()]


def all_pieces():
    """MUSICS pieces by their number in sound.h, then the STINGS."""
    import pieces_first
    import pieces_last
    import pieces_strata
    import stings
    music = [None] * 17
    music[1] = pieces_first.title()
    music[2] = pieces_first.cinder()
    music[3] = pieces_strata.rootwell()
    music[4] = pieces_strata.cistern()
    music[5] = pieces_strata.rime()
    music[6] = pieces_strata.foundry()
    music[7] = pieces_strata.salt()
    music[8] = pieces_strata.damp_stratum()
    music[9] = pieces_first.hearth()
    music[10] = pieces_first.machines()
    music[11] = pieces_last.beasts()
    music[12] = pieces_last.sorrow()
    music[13] = pieces_last.last_fight()
    music[14] = pieces_last.dawn()
    music[15] = pieces_last.deep()
    music[16] = pieces_last.prologue()
    return music + stings.all_stings()
