"""What the four say, and when: lists SAY of (where, event, who, line), here and
in the files of WORDS (tools/story_words.py and tools/realms/*_words.py), each
with its own SAY. all_lines() collects them, in that order.

where is the name of a region (tools/regions.py knows them), or "hotel:" for a
remark that fits anywhere in that realm, or "any", of which one is picked at a
time. Events 1..63 are
given to triggers in the regions; the others are named in story.h, as
STORY_WAITING and the like, and are written without the STORY_: as a name
(WAITING) or as a string ("WAITING"). who is IDLE, YIELD, SPIN or HALT, also as a
name or a string. The files of WORDS get these names without importing
anything. Several lines of one event are said one after the other, and may have
different speakers.

A line is what the subtitle shows. Where the voice should say something else,
the part is written {shown|spoken}. "~" is a pause that is not shown.

tools/gen_voice.py turns all of them into data/voice.dat and script.c.
"""
import glob
import os
import re

HERE = os.path.dirname(os.path.abspath(__file__))


def story_events():
    """The events named in story.h, without their STORY_."""
    names = {}
    with open(os.path.join(HERE, "..", "story.h")) as f:
        for name, value in re.findall(r"#define\s+STORY_(\w+)\s+(-?\d+)", f.read()):
            names[name] = int(value)
    for k in range(3):
        names["HINT%d" % (k + 1)] = names.get("HINT", 66) + k
    return names


globals().update(story_events())
START = globals().get("START", 0)
WAITING = globals().get("WAITING", 24)

SAY = []

WHO = {"IDLE": 0, "YIELD": 1, "SPIN": 2, "HALT": 3}
WORDS = [os.path.join(HERE, "story_words.py"), os.path.join(HERE, "realms", "*_words.py")]


class Line:
    """A line of the script and the file it is written in."""

    def __init__(self, where, event, who, text, source):
        """A line as written, with the file it comes from."""
        self.where, self.event, self.who, self.text, self.source = where, event, who, text, source


def all_lines():
    """Every line: those of SAY here, then those of the files of WORDS, each
    file read with the names of story.h's events and of the four already
    defined. A name of an event given as a string is looked up in story.h; one
    that is not there stays a string, for gen_voice.py to complain about."""
    names = story_events()
    out = [Line(w, e, who, text, "tools/script.py") for w, e, who, text in SAY]
    for pattern in WORDS:
        for path in sorted(glob.glob(pattern)):
            space = dict(names)
            space.update((w, w) for w in WHO)
            space["__file__"] = path
            space["__name__"] = "words"
            with open(path) as f:
                exec(compile(f.read(), path, "exec"), space)
            for entry in space.get("SAY", []) + space.get("WHEN", []):
                out.append(Line(*(tuple(entry) + (os.path.relpath(path, os.path.dirname(HERE)),))))
    for line in out:
        if isinstance(line.event, str) and line.event.upper() in names:
            line.event = names[line.event.upper()]
    return out


def shown(line):
    """The subtitle of a line."""
    line = re.sub(r"\{([^|}]*)\|[^}]*\}", r"\1", line).replace("~", " ")
    return re.sub(r" +", " ", line).strip()


def spoken(line):
    """What the voice is given; pauses are still marked with ~."""
    return re.sub(r"\{[^|}]*\|([^}]*)\}", r"\1", line)


# A hint is asked for and has to be understood: SPIN says it slower than
# anything else, in longer bursts with more air between them and fewer jumps
# of pitch; YIELD with less breath, and without trailing off. Measured with the
# speech recogniser, SPIN lost a quarter of the words of its hints at its own
# pace.
HINT_MANNER = {
    "SPIN": {"rate": 0.95, "burst": 5, "burst_gap": 170, "jumpy": 0.45, "crisp": 1.35},
    "YIELD": {"rate": 1.08, "breath": 0.12, "trail": 0.12, "soft": 120},
}

# Once they are free (the events below): YIELD a little louder, and without
# the apology in its breath (it begins at once, does not fade, hardly asks);
# SPIN has all the time in the world now: slower and lower, calmer leaps of
# pitch, longer bursts and pauses, no gasping; HALT a shade warmer: more
# melody, a little life in the pitch, a little less silence between words.
AFTER_EVENTS = ("BENCH_AFTER", "BACK_AFTER", "WAITING_AFTER")
AFTER_MANNER = {
    "YIELD": {"level": 116.0, "breath": 0.08, "soft": 70, "trail": 0.08, "ask": 0.35},
    "SPIN": {"rate": 0.98, "high": 176.0, "low": 150.0, "floor": 140.0, "accent": 34.0, "jumpy": 0.4,
             "burst": 6, "burst_gap": 200, "gasp": 0.15, "pause": 0.7, "tilde": 0.8, "crisp": 1.35},
    "HALT": {"high": 88.0, "accent": 13.0, "tremble": 0.25, "breath": 0.035, "word_gap": 150},
}


def manner(where, event, who, line):
    """How a line is said where it is not said as its speaker usually speaks:
    a dict of speech.STYLES keys, or None. The event is a number or its name."""
    names = story_events()
    if isinstance(event, str):
        event = names[event.upper()]
    hints = {names.get("HINT%d" % k) for k in (1, 2, 3)}
    if (event in hints or event >= names.get("LATE", 100)) and who in HINT_MANNER:
        return dict(HINT_MANNER[who])
    if event in {names.get(k) for k in AFTER_EVENTS} and who in AFTER_MANNER:
        return dict(AFTER_MANNER[who])
    return None


def everything_spoken():
    """All text whose words the voices have to know: the lines, and the words
    of the song if song.py has them."""
    out = [spoken(line.text) for line in all_lines()]
    try:
        import song
        if hasattr(song, "words"):
            out += song.words()
    except ImportError:
        pass
    return out
