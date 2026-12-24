"""The Stokers' song: the theme the whole of FIREDAMP's music grows from, and
the words that are sung to it at dawn.

D Dorian, 3/4, a verse of sixteen bars in four phrases: A rises through the
chord to the Dorian sixth (B) and turns; A' walks down to the keynote; B climbs
to the high D and leans on an A major chord; A'' is A again with a falling
close, its F over C a suspension that resolves.

Its head, D F A G, is what turns up everywhere else: in other keys and metres
through the strata, in the organ of the sixth boss, and against its inversion
(around D, D B G A) in the last fight.
"""
from music import chord, parse, pitch

PHRASES = (
    "D4/2 F4/1 | A4/2 G4/1 | B4/2 A4/1 | G4/2 A4/1",
    "G4/2 F4/1 | E4/2 D4/1 | C4/2 E4/1 | D4/3",
    "A4/1 B4/1 C5/1 | D5/2 C5/1 | B4/2 G4/1 | A4/2 A3/1",
    "D4/2 F4/1 | A4/2 G4/1 | F4/2 E4/1 | D4/3",
)
MELODY = " | ".join(PHRASES)

# The same, turned upside down around D.
INVERSION = " | ".join((
    "D4/2 B3/1 | G3/2 A3/1 | F3/2 G3/1 | A3/2 G3/1",
    "A3/2 B3/1 | C4/2 D4/1 | E4/2 C4/1 | D4/3",
    "G3/1 F3/1 E3/1 | D3/2 E3/1 | F3/2 A3/1 | G3/2 G4/1",
    "D4/2 B3/1 | G3/2 A3/1 | B3/2 C4/1 | D4/3",
))

# One chord a bar, in the middle of the keyboard, moving as little as it can.
CHORDS = [chord(c) for c in (
    "A2 D3 F3", "A2 C3 F3", "B2 D3 G3", "B2 E3 G3",
    "C3 E3 G3", "C3 E3 A3", "C3 E3 A3", "A2 D3 F3",
    "C3 E3 A3", "C3 F3 A3", "B2 D3 G3", "C#3 E3 A3",
    "A2 D3 F3", "A2 C3 F3", "G2 C3 E3", "A2 D3 F3",
)]
BASS = [pitch(n) for n in (
    "D2", "F2", "G2", "E2",
    "C2", "A1", "F1", "D2",
    "A1", "D2", "G1", "A1",
    "D2", "F2", "C2", "D2",
)]
NAMES = ("Dm", "F", "G", "Em", "C", "Am", "Fmaj7", "Dm", "Am", "Dm7", "G", "A", "Dm", "F", "C", "Dm")

# What is sung at dawn, a syllable to each note of MELODY: hyphens part the
# syllables of a word. Each verse has four lines; a line whose first word comes
# on the last beat of a phrase has that note as its pickup.
SETTING = (
    ("Keep the hearth and keep it low,", "the dark is sleep-ing down be-low.",
     "No-bo-dy up there knows our name,", "but ev-ery morn-ing is our flame."),
    ("Take the em-ber, take it down,", "be-neath the field, be-neath the town.",
     "Some-bo-dy small I'll nev-er know", "will keep the hearth and keep it low."),
)
VERSES = tuple(" ".join(line.replace("-", "") for line in verse) for verse in SETTING)

# Where the singing is in MUSIC_DAWN (pieces_last.dawn): its tempo, and the beat
# on which each verse begins. Marl sings the tune an octave down; in the
# second verse two more throats join him, a tenor above and a baritone below,
# a note to his note, so that the three make the chords of CHORDS (a
# suspension in bar 15 resolves in all of them at once).
DAWN_BPM = 72
DAWN_VERSES = (24, 84)
SUNG_SHIFT = -12
BREATH = 1.0                         # beats a line lets go early when its throat sings on after it
                                     # (more than speech.SING_LEAD, in which he breathes in; at 0.8
                                     # the breath after "low" was heard as cramped)
TENOR = ("F3/2 A3/1 | C4/2 C4/1 | D4/2 C4/1 | B3/2 C4/1 | C4/2 A3/1 | G3/2 F3/1 | E3/2 G3/1 | F3/3 | "
         "C4/1 D4/1 E4/1 | F4/2 E4/1 | D4/2 B3/1 | C#4/2 C#3/1 | F3/2 A3/1 | C4/2 C4/1 | A3/2 G3/1 | F3/3")
BARITONE = ("A2/2 D3/1 | F3/2 E3/1 | G3/2 F3/1 | E3/2 F3/1 | E3/2 D3/1 | C3/2 B2/1 | A2/2 C3/1 | A2/3 | "
            "E3/1 G3/1 A3/1 | F3/2 E3/1 | D3/2 B2/1 | E3/2 A2/1 | A2/2 D3/1 | F3/2 E3/1 | C3/2 C3/1 | D3/3")


def head(key=0, octave=0):
    """The first four notes, as pitches."""
    return [pitch(n) + key + 12 * octave for n in ("D4", "F4", "A4", "G4")]


def melody_notes():
    """MELODY as (pitch, the beat it begins on, beats)."""
    out, at = [], 0.0
    for ps, beats, _ in parse(MELODY):
        out.append((ps[0], at, beats))
        at += beats
    return out


def verse_lines(verse):
    """Verse 0 or 1 as its four lines: (text, the beat of the verse on which
    its first note falls, words), each word with its notes (pitch, beats) in
    the register of MELODY, a note to a syllable."""
    notes = melody_notes()
    k = 0
    lines = []
    for text in SETTING[verse]:
        first = notes[k][1]
        words = []
        for token in text.split():
            parts = token.strip(",.").lower().split("-")
            words.append(("".join(parts), [(notes[k + j][0], notes[k + j][2]) for j in range(len(parts))]))
            k += len(parts)
        lines.append((text.replace("-", ""), first, words))
    if k != len(notes):
        raise ValueError("song: verse %d has %d syllables for the %d notes of the tune" % (verse + 1, k, len(notes)))
    return lines


def sung_plan():
    """Every recording sung at dawn, in the order they follow the spoken lines
    in voice.dat: (text, throat 1..3, words, the beat of MUSIC_DAWN on which
    its first note falls, its length in beats). Words carry the pitches that
    throat sings. A line that its throat follows with another lets its last
    note go BREATH beats early, so that it is silent before the next one
    begins (voice.c starts a recording where the last one is)."""
    parts = {1: [p + SUNG_SHIFT for p, _, _ in melody_notes()],
             2: [ps[0] for ps, _, _ in parse(TENOR)],
             3: [ps[0] for ps, _, _ in parse(BARITONE)]}
    for throat in (2, 3):
        if [b for _, b, _ in parse(TENOR if throat == 2 else BARITONE)] != [b for _, _, b in melody_notes()]:
            raise ValueError("song: the part of throat %d does not go with the tune note for note" % throat)
    plan = []
    for throat, verses in ((1, (0, 1)), (2, (1,)), (3, (1,))):
        for verse in verses:
            lines = verse_lines(verse)
            k = 0
            for i, (text, first, words) in enumerate(lines):
                out = []
                length = 0.0
                for word, notes in words:
                    sung = []
                    for _, beats in notes:
                        sung.append((parts[throat][k], beats))
                        length += beats
                        k += 1
                    out.append((word, sung))
                if i + 1 < len(lines):
                    word, notes = out[-1]
                    notes[-1] = (notes[-1][0], notes[-1][1] - BREATH)
                    length -= BREATH
                plan.append((text, throat, out, DAWN_VERSES[verse] + first, length))
    return plan


def sung_style(speech, throat):
    """How throat 1..3 sings: Marl's full voice, the tenor a smaller man and
    the baritone a bigger one. A held note is no place for the roughness of
    his speech, which in a long vowel pops like a click; some of it stays,
    since he is old. He sings softly, with more breath in the voice than when
    he speaks (the long notes laid the buzz of the voice bare), and trembles
    less, for his vibrato is in the tune (speech.sing)."""
    return dict(speech.manner(100), size={1: 0.95, 2: 0.9, 3: 1.0}[throat], creak=15.0, rough=30.0, breath=0.18,
                tremor=0.0015)


def sung_lines(speech):
    """The frames of every recording of sung_plan(), and the subtitles of
    what is sung: (text, when it begins and how long it lasts, in 1/60 s
    from the beginning of MUSIC_DAWN) for the lines of the first throat,
    which has the tune."""
    beat_ms = 60000.0 / DAWN_BPM
    frames = []
    shown = []
    for text, throat, words, beat, length in sung_plan():
        for word, notes in words:
            names = speech.SUNG[word].split() if word in speech.SUNG else speech.pronounce(word)
            vowels = sum(1 for n in names if n.rstrip("012") in speech.VOWELS)
            if vowels != len(notes):
                raise ValueError("song: %r has %d vowels but %d notes in %r" % (word, vowels, len(notes), text))
        frames.append(speech.sing(words, beat_ms, sung_style(speech, throat)))
        if throat == 1:
            shown.append((text, int(round(beat * beat_ms * 0.06)), int(round(length * beat_ms * 0.06))))
    return frames, shown
