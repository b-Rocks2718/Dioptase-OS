"""The stings of sound.h: a few bars over whatever plays, which steps back for
them. All are written in D and moved into the key of the music that plays
(Piece.key)."""
import instruments as I
from music import CHAMBER, HALL, Score, chord, pitch


def lamp():
    """A lamp of the Stokers burns again: the head of the song, quick and
    bright, and a chord that stays a moment; the bells ring on after it (cut
    with the chord, the end was heard as abrupt)."""
    s = Score(120, seed=11)
    s.line(0, I.celesta(), "D5/0.5 F5/0.5 A5/0.5 G5/4.5", 0.42)
    s.line(0, I.iron(), "D4/1 A4/5", 0.28)
    s.chords(0.5, I.harmonium(), [chord("D4 F#4 A4")], 2.5, 0.22)
    return s.piece("lamp", 4, level=0.55, room=HALL)


def hearth():
    """A hearth burns: the reward of an hour. The close of the song in horns
    and voices, opening into D major, as the dawn will. (Eleven seconds of
    it, over the music held down, were heard as too long: seven now.)"""
    s = Score(84, seed=12)
    horns, voices, reeds, drums, low = I.horns(), I.choir(), I.harmonium(), I.timpani(), I.low_strings()
    s.line(0, horns, "D4/0.5 F4/0.5 A4/1 | G4/1 E4/1 F#4/1 | D4/4", 0.55)
    s.line(0, I.high_strings(), "A4/2 | C#5/3 | D5/4", 0.3, shift=12)
    for at, beats, top, under, bass in ((0, 2, "F4 A4", "A3 D4 F4", "D2"), (2, 3, "C#4 E4", "A3 C#4 E4", "A2"),
                                        (5, 4, "D4 F#4 A4", "A3 D4 F#4", "D2")):
        s.chords(at, voices, [chord(top)], beats, 0.25)
        s.chords(at, reeds, [chord(under)], beats, 0.2)
        s.note(at, beats, low, pitch(bass), 0.35 if at < 5 else 0.4)
    s.note(2, 3, drums, pitch("A2"), 0.4)
    s.note(5, 4, drums, pitch("D2"), 0.5)
    s.note(5, 7, I.iron(), pitch("D4"), 0.35)
    s.line(5, I.celesta(), "A5/0.5 D6/0.5 F#6/0.5 A6/5", 0.25)
    return s.piece("hearth burns", 10, level=0.6, room=HALL)


def found():
    """Something new: glass that rings up and up, over a shimmer."""
    s = Score(132, seed=13)
    s.line(0, I.glass(), "A5/0.5 D6/0.5 E6/0.5 A6/5", 0.32)
    s.line(0.25, I.celesta(), "D5/0.5 E5/0.5 A5/0.5 D6/4.5", 0.22)
    s.chords(0, I.high_strings(), [chord("D5 E5 A5")], 4, 0.18)
    return s.piece("found", 5, level=0.55, room=HALL)


def out():
    """The fire goes out: the head upside down, sinking, and a breath. Low
    strings hold the chords (low reeds were heard as a kazoo)."""
    s = Score(60, seed=14)
    s.line(0, I.cello(), "D4/1 B3/0.5 G3/0.5 | F3/2", 0.5)
    s.chords(0, I.low_strings(), [chord("D3 F3 A3"), chord("C#3 E3 G3")], 2, 0.2)
    s.note(2, 2, I.low_strings(), pitch("D2"), 0.35)
    s.note(2, 2, I.iron(), pitch("A3"), 0.22)
    return s.piece("out", 4, level=0.55, room=CHAMBER)


def boss():
    """Its name appears: a blow of brass and iron, and a roll. The rub of D
    against E flat is in the horns only, above open fifths in the trombones
    (with both low it was heard as mud); iron on iron makes the blow sharp,
    and the brass and the low strings hang on after the roll (the blow was
    heard as muffled, the chord as fading too soon)."""
    s = Score(100, seed=15)
    s.chords(0, I.trombones(), [chord("A2 D3 A3")], 4, 0.6)
    s.chords(0, I.horns(), [chord("A3 D4 Eb4")], 3.5, 0.45)
    s.note(0, 3, I.anvil(), pitch("D6"), 0.65)
    s.note(0, 1, I.clank(), 60, 0.6)
    s.note(0, 1, I.big_drum(), 60, 0.8)
    for k in range(10):
        s.note(0.5 + 0.2 * k, 0.2, I.timpani(), pitch("D2"), 0.2 + 0.04 * k, hold=1.0)
    s.note(2.5, 1.5, I.big_drum(), 60, 0.7)
    s.note(2.5, 3.5, I.low_strings(), pitch("D2"), 0.45)
    return s.piece("boss", 4, level=0.55, room=HALL)


def all_stings():
    """The STINGS stings in the order of sound.h."""
    return [lamp(), hearth(), found(), out(), boss()]
