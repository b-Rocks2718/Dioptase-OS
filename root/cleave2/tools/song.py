"""The song at the end, "Wait for me": its words, who sings what on which
notes, and when.

Each of the four sings alone first, on its own part of the tune (tune.py);
IDLE on the old verse of the first game's song. Then all four together: IDLE on
the tune of the old chorus with new words, and each of the others on its own
part with its own words again, the way they once hummed it; SPIN, which has
learned to stop, hums. Last, all four sing the same words in one chord.

A line is written as tokens: "word:Bb3/2" is a syllable on a note of two
beats; "never:A3/2,F3/1" gives each syllable of a word its note; "you:D5/1+F5/1"
holds one syllable over two notes; "-/1" is a rest of a beat. Pitches are
written as they sound. BEAT_MS is a beat; three to a bar. Bars are counted
from 1 at the beginning of the song; a line begins at (bar, beat), beat 1 to
3.5.

gen_voice.py makes recordings() of everything sung, in order, and writes
subtitles() into script.c; gen_music.py lays the song and its band out from
LINES, SINGING and CHORDS (song_piece in gen_music.py).
"""
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)

BEAT_MS = 480.0
BARS = 102                           # with the band's ending

# Where the parts of the song begin (bars).
INTRO, VERSE, YIELDS, SPINS, HALTS, CHORUS, CLOSE, OUTRO = 1, 5, 23, 41, 57, 73, 89, 99

# Chords, a bar each, from bar 1.
_VERSE = "F Dm Bb C  F Dm Gm C  F F7 Bb Bbm  F C C7 F"
_TUNE = "Bb C Am Dm  Gm C F F7  Bb Bbm F Dm  Gm C F F7"
CHORDS = (["F", "Dm", "Bb", "C"] + _VERSE.split() + ["F", "F7"] + _TUNE.split() + ["F", "F7"] + _TUNE.split() * 3
          + "Dm Am Bb F F  Bb C F F F".split() + ["Bb", "Bbm", "F", "F"])
assert len(CHORDS) == BARS

# What is sung: (name, who, bar, beat, tokens, subtitle). A subtitle of None
# shows nothing; "|" in a subtitle splits it into two that follow each other,
# at the token that begins with "|".
IDLE, YIELD, SPIN, HALT = range(4)
TOGETHER = 4
LINES = [
    # IDLE, on the verse of the first game's song.
    ("verse1", IDLE, 4, 3, "There:C3/1 was:F3/2 a:G3/1 window:A3/2,F3/1 with:D3/2 a:F3/1 light:G3/2 -/1",
     "There was a window with a light."),
    ("verse2", IDLE, 8, 3, "I:C3/1 told:F3/2 you:G3/1 people:A3/2,C4/1 leave:Bb3/2 them:A3/1 on:G3/2 -/1",
     "I told you people leave them on."),
    ("verse3", IDLE, 12, 3, "But:A3/1 someone:C4/2,Bb3/1 sat:A3/2 there:F3/1 every:D4/2,C4/1 night:Bb3/2 -/1",
     "But someone sat there every night"),
    ("verse4", IDLE, 16, 3, "and:Bb3/1 never:A3/2,F3/1 knew:G3/2 how:E3/1 long:D3/2 you'd:E3/1 gone:F3/3",
     "and never knew how long you'd gone."),
    # YIELD, on its answers: the second and third beat, and once, at last, the first.
    ("yield1", YIELD, 24, 2, "after:G4/0.5,F4/0.5 you:E4/1 -/1 no:E4/1 after:D4/0.5,C4/0.5 -/1 you:D4/1+F4/1",
     "After you. No, after you."),
    ("yield2", YIELD, 28, 1.5, "I'd:C4/0.5 like:E4/1 to:C4/1 -/1 sing:C4/1 if:A3/1 -/1 no:C4/0.5 one:D4/0.5 minds:Eb4/1",
     "I'd like to sing, if no one minds."),
    ("yield3", YIELD, 32, 1.5, "I:Db4/0.5 never:F4/0.5,Eb4/0.5 have:Db4/1 -/0.5 begun:A3/0.5,C4/1 a:A3/1 -/1 thing:D4/1+F4/1",
     "I never have begun a thing."),
    ("yield4", YIELD, 36, 1.5, "I:C4/0.5 think:E4/0.5 I:E4/0.5 just:G4/1 did:F4/1 -/1 is:C4/0.5 that:C4/0.5 -/1 all:A3/1 right:C4/1",
     "I think I just did. Is that all right?"),
    # SPIN, on its wheel, an eighth a syllable, until it stops.
    ("spin1", SPIN, 41, 1, "any:F3/0.5,Bb3/0.5 moment:D4/0.5,C4/0.5 any:Bb3/0.5,A3/0.5 moment:G3/0.5,C4/0.5 any:E4/0.5,D4/0.5 "
     "moment:C4/0.5,Bb3/0.5 now:A3/0.5 |I:C4/0.5 can:E4/0.5 stop:D4/0.5 I:C4/0.5 can:Bb3/0.5 stop:F3/0.5 I:A3/0.5 will:D4/0.5 "
     "show:C4/0.5 you:Bb3/0.5 how:A3/0.5",
     "Any moment, any moment, any moment now,|I can stop, I can stop, I will show you how,"),
    ("spin2", SPIN, 45, 1, "I:G3/0.5 was:Bb3/0.5 holding:D4/0.5,Bb3/0.5 up:A3/0.5 the:F3/0.5 sky:G3/0.5 and:C4/0.5 it:E4/0.5 "
     "was:D4/0.5 holding:C4/0.5,Bb3/0.5 on:A3/0.5 to:C4/0.5 me:F4/0.5+E4/0.5+D4/0.5+C4/0.5",
     "I was holding up the sky and it was holding on to me,"),
    ("spin3", SPIN, 48, 1, "any:A3/0.5,C4/0.5 moment:Eb4/0.5,D4/0.5 any:C4/0.5,Bb3/0.5 moment:F3/0.5,Bb3/0.5",
     "any moment, any moment"),
    ("spin4", SPIN, 51, 1, "see:A3/3+C4/3", "... see?"),
    # HALT, a word to a bar.
    ("halt1", HALT, 57, 1, "wait:Bb2/3 for:C3/3 me:A2/3+D2/3", "Wait for me."),
    ("halt2", HALT, 61, 1, "I:G2/3 am:C2/3 here:F2/3+Eb2/3", "I am here."),
    ("halt3", HALT, 65, 1, "I:D2/3 heard:Db2/3 you:C2/3+D2/3", "I heard you."),
    # All four: IDLE on the old chorus, the others as above (SINGING).
    ("chorus1", IDLE, 72, 3, "so:A3/1 wait:D4/1 for:C4/1 me:Bb3/1 wait:C4/2 I'm:G3/1 on:A3/2 my:C4/1 way:A3/2 -/1",
     "So wait for me, wait. I'm on my way."),
    ("chorus2", IDLE, 76, 3, "I:G3/1 count:Bb3/2 to:A3/1 zero:G3/2,E3/1 every:F3/2,G3/1 day:A3/3",
     "I count to zero every day."),
    ("chorus3", IDLE, 81, 1, "four:D4/1 of:D4/1 us:C4/1 at:Db4/2 a:Bb3/1 time:C4/2 that's:A3/1 fine:A3/2 -/1",
     "Four of us at a time, that's fine:"),
    ("chorus4", IDLE, 84, 3, "the:A3/1 wait:Bb3/1 is:Bb3/1 yours:A3/1 as:G3/1 well:F3/1 as:E3/1 mine:F3/5",
     "the wait is yours as well as mine."),
]
# The close: one line for all four, IDLE on the tune of the old song's end and
# the others on notes of the chord above and below it (harmonize).
CLOSE_LINES = [
    ("close1", 88, 3, "to:F3/1 part:A3/1 is:G3/1 to:F3/1 go:E3/2 to:C3/1 join:F3/1 is:E3/1 to:D3/1 stay:C3/2 -/1",
     "To part is to go. To join is to stay."),
    ("close2", 92, 3, "we:C3/1 looked:D3/2 it:F3/1 up:G3/2 it:C3/1 goes:A3/2 both:G3/1 ways:F3/6",
     "We looked it up. It goes both ways."),
]
# Lines sung again in the chorus, at the half rate: (name, bar, beat, up). With
# up, a recording of its own is made that far higher: YIELD sings its solo an
# octave below its part, where its words can be understood, and its part as
# written in the chorus.
SINGING = [("yield1", 74, 2, 12), ("yield2", 78, 1.5, 12), ("yield3", 82, 1.5, 12), ("yield4", 86, 1.5, 12),
           ("halt1", 73, 1, 0), ("halt2", 77, 1, 0), ("halt3", 81, 1, 0)]
# Who sings at half the rate when alone (HALT, as when it speaks).
ALONE_HALF = {IDLE: 0, YIELD: 0, SPIN: 0, HALT: 1}
# How each one sings, against how it speaks (speech.STYLES).
MANNER = {IDLE: {"level": 58.0}, YIELD: {"level": 58.0}, SPIN: {"level": 60.0}, HALT: {"level": 70.0}}
SOFT = {"spin4": {"level": 44.0}}

NAMES = {"C": 0, "D": 2, "E": 4, "F": 5, "G": 7, "A": 9, "B": 11}
WHO_NAMES = ["IDLE", "YIELD", "SPIN", "HALT"]


def note(name):
    """The number of a note such as Ab4; C4 is 60."""
    n = NAMES[name[0]]
    rest = name[1:]
    while rest[0] in "b#":
        n += -1 if rest[0] == "b" else 1
        rest = rest[1:]
    return n + 12 * (int(rest) + 1)


def parse(tokens):
    """[(word, [(pitch, beats, joined)])] from tokens; a rest is (None, [(None, beats, False)])."""
    out = []
    for token in tokens.split():
        token = token.lstrip("|")
        word, notes = token.split(":") if ":" in token else (None, token)
        if word is None or notes.startswith("-") or word == "-":
            out.append((None, [(None, float(notes.split("/")[1]), False)]))
            continue
        parsed = []
        for syllable in notes.split(","):
            for k, held in enumerate(syllable.split("+")):
                pitch, beats = held.split("/")
                parsed.append((note(pitch), float(beats), k > 0))
        out.append((word.lower(), parsed))
    return out


def beats_of(tokens):
    """How many beats a line lasts, rests included."""
    return sum(b for _, ns in parse(tokens) for _, b, _ in ns)


def start_beat(bar, beat):
    """Beats from the beginning of the song."""
    return (bar - 1) * 3 + (beat - 1)


def chord_at(beat):
    """Root and pitch classes of the chord at a beat of the song."""
    import tune
    return tune.chord(CHORDS[min(int(beat // 3), BARS - 1)])


def harmonize(tokens, voice):
    """The same words on notes of the chord: voice 1 a chord note a fifth or
    more above the tune (YIELD, high), 2 one between (SPIN), 3 the root, low
    (HALT)."""
    words = parse(tokens)
    beat = 0.0
    out = []
    for word, notes in words:
        new = []
        for pitch, beats, joined in notes:
            if pitch is None:
                new.append((None, beats, joined))
                beat += beats
                continue
            root, pcs = chord_at(beat + harmonize.start)
            if voice == 1:
                n = pitch + 7
                while n % 12 not in pcs:
                    n += 1
            elif voice == 2:
                n = pitch + 3
                while n % 12 not in pcs:
                    n += 1
            else:
                n = 41 + (root - 41) % 12
                if n > 50:
                    n -= 12
            new.append((n, beats, joined))
            beat += beats
        out.append((word, new))
    return out


harmonize.start = 0.0


def recordings_plan():
    """Everything sung, in the order of voice.dat: (name, who, words, half)."""
    plan = []
    for name, who, bar, beat, tokens, _ in LINES:
        plan.append((name, who, parse(tokens), 0 if name.startswith("chorus") else ALONE_HALF[who]))
    for name, bar, beat, up in SINGING:
        if up:
            who, tokens = next((w, t) for n, w, _, _, t, _ in LINES if n == name)
            plan.append((name + "_up", who, [(w, [(p + up if p else p, b, j) for p, b, j in ns]) for w, ns in parse(tokens)], 1))
    for name, bar, beat, tokens, _ in CLOSE_LINES:
        harmonize.start = start_beat(bar, beat)
        plan.append((name, IDLE, parse(tokens), 0))
        for voice, who in ((1, YIELD), (2, SPIN), (3, HALT)):
            plan.append((name + "_" + WHO_NAMES[who].lower(), who, harmonize(tokens, voice), 1))
    return plan


def recordings():
    """(who, frames, half) of everything sung, for gen_voice.py."""
    import speech
    out = []
    for name, who, words, half in recordings_plan():
        style = dict(MANNER[who], **SOFT.get(name.split("_")[0], {}))
        out.append((who, speech.sing(words, BEAT_MS, WHO_NAMES[who], style), half))
    return out


def number_of(name):
    """The place of a recording among those of the song."""
    for i, (n, _, _, _) in enumerate(recordings_plan()):
        if n == name:
            return i
    raise KeyError(name)


def events():
    """When each recording is to begin: (beat of its first note, recording
    number, who, at half the rate), for the SONG piece."""
    out = []
    for name, who, bar, beat, tokens, _ in LINES:
        out.append((start_beat(bar, beat), number_of(name), who, 0 if name.startswith("chorus") else ALONE_HALF[who]))
    for name, bar, beat, up in SINGING:
        who = YIELD if name.startswith("yield") else HALT
        out.append((start_beat(bar, beat), number_of(name + "_up" if up else name), who, 1))
    for name, bar, beat, tokens, _ in CLOSE_LINES:
        out.append((start_beat(bar, beat), number_of(name), IDLE, 0))
        for who in (YIELD, SPIN, HALT):
            out.append((start_beat(bar, beat), number_of(name + "_" + WHO_NAMES[who].lower()), who, 1))
    return sorted(out)


def subtitles():
    """(part, start tick, who, ticks, text) for script.c: part 0..3 the solos
    of the four, 4 the chorus, 5 the close; who TOGETHER where all sing."""
    out = []
    tick = BEAT_MS * 60 / 1000.0
    for name, who, bar, beat, tokens, text in LINES:
        if not text:
            continue
        part = 4 if name.startswith("chorus") else who
        shown_who = TOGETHER if part == 4 else who
        pieces = text.split("|")
        if len(pieces) == 1:
            out.append((part, int(start_beat(bar, beat) * tick), shown_who, int(beats_of(tokens) * tick), text))
            continue
        # Split where the token marked with "|" begins.
        toks = tokens.split()
        cut = next(i for i, t in enumerate(toks) if t.startswith("|"))
        first = beats_of(" ".join(toks[:cut]))
        out.append((part, int(start_beat(bar, beat) * tick), shown_who, int(first * tick), pieces[0]))
        out.append((part, int((start_beat(bar, beat) + first) * tick), shown_who,
                    int((beats_of(tokens) - first) * tick), pieces[1]))
    for name, bar, beat, tokens, text in CLOSE_LINES:
        out.append((5, int(start_beat(bar, beat) * tick), TOGETHER, int(beats_of(tokens) * tick), text))
    return sorted(out, key=lambda x: x[1])


def words():
    """The text of everything sung, for the lexicon."""
    return [" ".join(w for w, _ in parse(t) if w) for _, _, _, _, t, _ in LINES] + \
        [" ".join(w for w, _ in parse(t) if w) for _, _, _, t, _ in CLOSE_LINES]


if __name__ == "__main__":
    import tune
    for name, who, words_, half in recordings_plan():
        print("%-14s %-5s %s %s" % (name, WHO_NAMES[who], "half" if half else "full",
                                     " ".join("%s:%s" % (w or "-", ",".join(tune.name_of(p) if p else "-" for p, _, _ in ns)) for w, ns in words_)))
    print(len(subtitles()), "subtitles,", BARS * 3 * BEAT_MS / 1000, "s")
