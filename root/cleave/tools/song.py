"""The song at the end: its words, its tune, and the chords under it.

Three beats to a bar. A line of the song is written as the bar it starts in and
its syllables with their notes, "word:note/beats"; a word of several syllables
has several notes, separated by commas. The notes are written in C; the whole
song is moved down by TRANSPOSE so that it lies where IDLE speaks. A line that
begins with an upbeat has the bar number of its first full bar and starts one
beat earlier; upbeats are marked with a leading ^.
"""

BEAT_MS = 432                        # a slow waltz
TRANSPOSE = -7                       # down to F

# Bars at which the parts begin.
INTRO, VERSE1, CHORUS1, BETWEEN, VERSE2, CHORUS2, OUTRO, LAST, BARS = 0, 8, 24, 40, 44, 60, 76, 86, 94

SONG = [
    # (bar, notes, what the subtitle shows)
    (VERSE1 + 0, "^I:G3/1 left:C4/2 a:D4/1 light:E4/2 on:C4/1 in:A3/2 the:C4/1 loop:D4/3", "I left a light on in the loop,"),
    (VERSE1 + 4, "^a:G3/1 little:C4/2,D4/1 room:E4/2 a:G4/1 door:F4/2 or:E4/1 two:D4/3", "a little room, a door or two."),
    (VERSE1 + 8, "^you:E4/1 cut:G4/2 the:F4/1 wall:E4/2 you:C4/1 looked:A4/2 right:G4/1 through:F4/3", "You cut the wall, you looked right through,"),
    (VERSE1 + 12, "^and:F4/1 i:E4/2 had:C4/1 nothing:D4/2,B3/1 else:A3/2 to:B3/1 do:C4/3", "and I had nothing else to do."),

    (CHORUS1 + 0, "^so:E4/1 go:A4/1 on:G4/1 go:F4/1 home:G4/2 i'll:D4/1 be:E4/2 all:G4/1 right:E4/3", "So go on, go home. I'll be all right."),
    (CHORUS1 + 4, "^i:D4/1 count:F4/2 to:E4/1 zero:D4/2,B3/1 every:C4/2,D4/1 night:E4/3", "I count to zero every night."),
    (CHORUS1 + 8, "one:A4/1 of:A4/1 us:G4/1 at:Ab4/2 a:F4/1 time:G4/2 that's:E4/1 fine:E4/3", "One of us at a time, that's fine:"),
    (CHORUS1 + 12, "^the:E4/1 time:F4/2 you:E4/1 don't:D4/1 use:C4/1 is:B3/1 mine:C4/5", "the time you don't use is mine."),

    (VERSE2 + 0, "^they:G3/1 wrote:C4/2 me:D4/1 in:E4/2 a:C4/1 line:A3/2 or:C4/1 so:D4/3", "They wrote me in a line or so,"),
    (VERSE2 + 4, "^a:G3/1 jump:C4/2 to:D4/1 where:E4/2 i:G4/1 always:F4/2,E4/1 go:D4/3", "a jump to where I always go."),
    (VERSE2 + 8, "nobody:G4/1,G4/1,F4/1 waits:E4/2 the:C4/1 way:A4/2 i:G4/1 do:F4/3", "Nobody waits the way I do;"),
    (VERSE2 + 12, "^i:F4/1 learned:E4/2 it:C4/1 waiting:D4/2,B3/1 here:A3/2 for:B3/1 you:C4/3", "I learned it waiting here for you."),

    (CHORUS2 + 0, "^so:E4/1 go:A4/1 on:G4/1 go:F4/1 home:G4/2 turn:D4/1 off:E4/2 the:G4/1 screen:E4/3", "So go on, go home. Turn off the screen."),
    (CHORUS2 + 4, "^i'll:D4/1 keep:F4/2 the:E4/1 quiet:D4/2,B3/1 in:C4/2 between:D4/1,E4/3", "I'll keep the quiet in between."),
    (CHORUS2 + 8, "one:A4/1 of:A4/1 us:G4/1 at:Ab4/2 a:F4/1 time:G4/2 that's:E4/1 fine:E4/3", "One of us at a time, that's fine."),
    (CHORUS2 + 12, "^you:E4/1 had:F4/2 your:E4/1 turn:D4/2 and:C4/1 this:A3/2 is:B3/1 mine:C4/4", "You had your turn, and this is mine."),

    (OUTRO + 0, "^to:C4/1 cleave:E4/1 is:D4/1 to:C4/1 cut:B3/2 to:G3/1 cleave:C4/1 is:B3/1 to:A3/1 stay:G3/3", "To cleave is to cut. To cleave is to stay."),
    (OUTRO + 5, "^i:G3/1 looked:A3/2 it:C4/1 up:D4/2 it:G3/1 goes:E4/2 both:D4/1 ways:C4/6", "I looked it up. It goes both ways."),
]

# Chords, one to a bar; a bar with two has them separated by a slash (the
# second on the last beat).
CHORDS = {
    INTRO: "C Am F G C Am G C",
    VERSE1: "C Am F G  C Am Dm G  C C7 F Fm  C G G7 C",
    CHORUS1: "F G Em Am  Dm G C C7  F Fm C Am  Dm G C C",
    BETWEEN: "F Fm C G",
    VERSE2: "C Am F G  C Am Dm G  C C7 F Fm  C G G7 C",
    CHORUS2: "F G Em Am  Dm G C C7  F Fm C Am  Dm G G7 C",
    OUTRO: "Am Em F C C  F G C C C",
    LAST: "F Fm C C F Fm C C",
}

NAMES = {"C": 0, "D": 2, "E": 4, "F": 5, "G": 7, "A": 9, "B": 11}


def note(name):
    """The number of a note such as Ab4; C4 is 60."""
    n = NAMES[name[0]]
    rest = name[1:]
    while rest[0] in "b#":
        n += -1 if rest[0] == "b" else 1
        rest = rest[1:]
    return n + 12 * (int(rest) + 1)


def syllables(line):
    """[(word, [(note, beats), ...])], and whether there is an upbeat."""
    up = line.startswith("^")
    out = []
    for part in line.lstrip("^").split():
        word, notes = part.split(":")
        out.append((word.lower(), [(note(n.split("/")[0]) + TRANSPOSE, float(n.split("/")[1])) for n in notes.split(",")]))
    return out, up


def start_ms(bar, up):
    """When a line begins, from the beginning of the song."""
    return (bar * 3 - (1 if up else 0)) * BEAT_MS


MANNER = {"level": 86.0}

# The other cores join in: for these lines of SONG, by number, how many voices
# besides the first one sing.
JOIN = {13: 1, 14: 3, 15: 3}

QUALITY = {"": (0, 4, 7), "m": (0, 3, 7), "7": (0, 4, 7, 10)}


def chord_at(beat):
    """Pitch classes of the chord at a beat of the song, root first."""
    bar = int(beat // 3)
    part = max(b for b in CHORDS if b <= bar)
    name = CHORDS[part].split()[bar - part]
    root = NAMES[name[0]]
    return [(root + k + TRANSPOSE) % 12 for k in QUALITY[name[1:]]]


def harmony(number, voice):
    """The line of voice 1..3 under line `number`: the nearest notes of the
    chord below the tune, each voice under the one before."""
    bar, notes, _ = SONG[number]
    words, up = syllables(notes)
    beat = bar * 3 - (1 if up else 0)
    out = []
    last = None
    for word, ns in words:
        new = []
        for pitch, beats in ns:
            chord = chord_at(beat)
            n = pitch
            for _ in range(voice):
                n -= 3
                while n % 12 not in chord:
                    n -= 1
            # Stay where it was if that fits as well.
            if last is not None and last % 12 in chord and abs(last - n) < 5 and last < pitch - 2:
                n = last
            last = n
            new.append((n, beats))
            beat += beats
        out.append((word, new))
    return out


def parts():
    """Everything to be sung: the lines, then the other voices."""
    out = [syllables(notes)[0] for _, notes, _ in SONG]
    for number in sorted(JOIN):
        for voice in range(1, JOIN[number] + 1):
            out.append(harmony(number, voice))
    return out
