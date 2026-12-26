"""Write data/voice.dat, what the four throats do for every line, and
script.c, the lines with who says them and the time each one takes.

    python3 tools/gen_voice.py [-check]

-check only reads the script, says what is wrong with it and which words the
lexicon does not know, and writes nothing. The lines come from tools/script.py,
tools/story_words.py and tools/realms/*_words.py (script.all_lines).

voice.dat (score.h): a magic number, the number of recordings, how many of
them are lines of the script, where the hums are, and for each recording where
it is in the file, its number of frames, the throat that says it and whether it
is made at half the rate; then the recordings, packed as voice.c describes.
First come the lines of tools/script.py in their order, then everything that is
sung (song.py), whose first number music.dat names. Last, on a word boundary,
how the four hum (struct Hums, from tools/hums.py).

script.c: struct Line {int where; int event; int who; int ticks; char* text;}
for every line, where being the number of its region (-1 for any) and who
WHO_ of score.h; and the lines of the song, where `event` is the tick at which
a line begins, who the one who sings it (4: all four together) and `where`
the number of its part of the song.
"""
import os
import re
import struct
import sys

# The machine is shared: numerical libraries get one thread each.
for _name in ("OPENBLAS_NUM_THREADS", "OMP_NUM_THREADS", "MKL_NUM_THREADS"):
    os.environ.setdefault(_name, "1")

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import hums
import script
import speech

MAGIC = 0x32434F56                   # "VOC2"
VOICE_MAX = 1024
SCRIPT_MAX = 520
SENTENCE_MAX = 126                   # letters: two rows of ROW (story.c), less the name and an uneven break
ORDER = [0, 4, 5, 6, 2, 3, 13, 1, 7, 8, 9, 10, 11, 12, 14, 15, 16, 17]
# How far each number of a frame may be off before it is worth writing down:
# the pitch by 3/8 Hz (6 cents at 100 Hz), the buzz and the first three
# resonances by one step (4, 12 and 16 Hz), their widths by two. That keeps a
# recording at about 3.6 bytes a frame, which 450 lines need to fit into
# voice.dat's 2.5 MB with the music.
SLACK = np.array([24, 0, 1, 0, 1, 1, 1, 2, 2, 2, 0, 0, 0, 0, 0, 0, 0, 0])
# Who speaks at half the rate: nobody. (HALT did, being far away behind ice, but
# then its s and t could not be told apart.)
HALF = {"IDLE": 0, "YIELD": 0, "SPIN": 0, "HALT": 0}


def pack(frames):
    """A recording in the format of voice.c."""
    out = bytearray()
    now = np.zeros(18, int)
    for row in frames.astype(int):
        off = np.abs(row - now) > SLACK
        off |= (row == 0) & (now != 0)
        if off[1]:
            off[0] = True
        mask = 0
        for k, col in enumerate(ORDER):
            if off[col]:
                mask |= 1 << k
        if mask >> 7:
            out += bytes([(mask & 127) | 128, (mask >> 7) & 255, mask >> 15])
        else:
            out.append(mask)
        out += bytes(int(row[col]) for col in ORDER if off[col])
        now = np.where(off, row, now)
    return bytes(out)


def region_numbers():
    """The number of every region, by name, and where they were found: in
    regions.h if tools/regions.py has written one, else in its ORDER, else in
    the order the realms register them."""
    path = os.path.join(HERE, "..", "regions.h")
    if os.path.exists(path):
        with open(path) as f:
            text = f.read()
        found = re.findall(r"#define\s+REGION_(\w+)\s+(\d+)", text)
        if found:
            out = {name.lower(): int(n) for name, n in found}
            # "hotel:" is anywhere in that realm: WHERE_REALM of story.h.
            out.update((name.lower() + ":", -10 - int(n)) for name, n in re.findall(r"#define\s+REALM_(\w+)\s+(\d+)", text))
            return out, "regions.h"
    text = open(os.path.join(HERE, "regions.py")).read()
    order = re.search(r"^ORDER\s*=\s*\[(.*?)\]", text, re.S | re.M)
    if order:
        names = re.findall(r"[\"'](\w+)[\"']", order.group(1))
        return {n: i for i, n in enumerate(names)}, "regions.ORDER"
    realms = re.findall(r"[\"'](\w+)[\"']", re.search(r"^REALMS\s*=\s*\[(.*?)\]", text, re.M).group(1))
    names = []
    for realm in realms:
        path = os.path.join(HERE, "realms", realm + ".py")
        if os.path.exists(path):
            names += re.findall(r"@region\(\s*[\"'](\w+)[\"']", open(path).read())
    return {n: i for i, n in enumerate(names)}, "the order of tools/realms/*.py"


def check(lines, regions):
    """Problems with the script, as sentences; empty if there are none."""
    problems = []
    events = script.story_events()
    if len(lines) > SCRIPT_MAX:
        problems.append("there are %d lines, and script.c has room for %d (SCRIPT_MAX)" % (len(lines), SCRIPT_MAX))
    for i, l in enumerate(lines):
        at = "%s, line %d (%r)" % (l.source, i, str(l.text)[:30])
        if not isinstance(l.event, int) or l.event < 0:
            problems.append("%s: the event %r is neither a number nor one of story.h's: %s" % (at, l.event, ", ".join(sorted(events))))
        if l.who not in script.WHO:
            problems.append("%s: %r is not one of %s" % (at, l.who, ", ".join(script.WHO)))
        if not isinstance(l.text, str) or not script.shown(l.text):
            problems.append("%s is empty" % at)
        elif '"' in script.shown(l.text) or "\\" in script.shown(l.text):
            problems.append("%s has a quotation mark or backslash, which the subtitles cannot show" % at)
        else:
            most = max(map(len, re.split(r"(?<=[.!?]) ", script.shown(l.text))))
            if most > SENTENCE_MAX:
                problems.append("%s has a sentence of %d letters; two rows of subtitles hold %d" % (at, most, SENTENCE_MAX))
    return problems


def song_parts():
    """What is sung: a list of (who, frames, half), or none if song.py has none."""
    try:
        import song
    except ImportError:
        return []
    if not hasattr(song, "recordings"):
        return []
    return song.recordings()


def main():
    """Read the script, check it, synthesize every line and song, and write voice.dat and script.c."""
    only_check = "-check" in sys.argv
    regions, source = region_numbers()
    lines = script.all_lines()
    # Lines for rooms that are still to be built wait until they are.
    missing = sorted({l.where for l in lines if l.where != "any" and l.where not in regions})
    if missing:
        print("gen_voice: left out what is said in regions that do not exist:", ", ".join(missing))
    lines = [l for l in lines if l.where not in missing]
    problems = check(lines, regions)
    if problems:
        for p in problems:
            print("gen_voice:", p)
        sys.exit(1)
    takes = []
    for l in lines:
        frames = speech.speak(script.spoken(l.text), l.who, script.manner(l.where, l.event, l.who, l.text))
        takes.append((frames, script.WHO[l.who], HALF[l.who]))
    sung = song_parts()
    for who, frames, half in sung:
        takes.append((frames, who, half))
    if speech.UNKNOWN:
        print("gen_voice: %d words are not in tools/lexicon.txt and were guessed by rule (tools/guess.py);" % len(speech.UNKNOWN))
        print("  add them with tools/lexicon.py and the CMU dictionary, or by hand:")
        for w in sorted(speech.UNKNOWN):
            print("    %s %s" % (w, " ".join(speech.UNKNOWN[w])))
    if only_check:
        print("%d lines, regions from %s; nothing written" % (len(lines), source))
        return
    if len(takes) > VOICE_MAX:
        sys.exit("gen_voice: %d recordings, and voice.dat has room for %d (VOICE_MAX in score.h)" % (len(takes), VOICE_MAX))
    packed = [pack(f) for f, _, _ in takes]
    at = 16 + 16 * len(packed)
    table = b""
    for (f, who, half), p in zip(takes, packed):
        table += struct.pack("<iiii", at, len(f), who, half)
        at += len(p)
    # The hums, on a word boundary after the recordings.
    body = b"".join(packed)
    body += b"\0" * (-at % 4)
    at += -at % 4
    pitches, waves = hums.all_tables()
    body += struct.pack("<16i", *pitches) + struct.pack("<%di" % len(waves), *waves)
    head = struct.pack("<iiii", MAGIC, len(packed), len(lines), at)
    with open(os.path.join(HERE, "..", "data", "voice.dat"), "wb") as f:
        f.write(head + table + body)
    at += 64 + 4 * len(waves)
    ticks = [int(len(f) * speech.FRAME_MS * 60 / 1000) for f, _, _ in takes[:len(lines)]]
    rows = [(-1 if l.where == "any" else regions[l.where], l.event, script.WHO[l.who], t, script.shown(l.text))
            for l, t in zip(lines, ticks)]
    song_lines = []
    try:
        import song
        if hasattr(song, "subtitles"):
            song_lines = song.subtitles()
    except ImportError:
        pass
    write_c(os.path.join(HERE, "..", "script.c"), rows, song_lines)
    print("%d lines (%d s spoken), %d sung, %d bytes; regions from %s" % (
        len(lines), sum(ticks) / 60, len(sung), at, source))


def write_c(path, lines, song_lines):
    """script.c: the lines, and those of the song."""
    def text(s):
        """A subtitle as a C string can hold it."""
        return s.replace("\\", "").replace('"', "'")
    with open(path, "w") as f:
        f.write("/* Generated from tools/script.py and tools/song.py by tools/gen_voice.py; do not edit. */\n")
        f.write('#include "story.h"\n\nint script_count = %d;\n\n' % len(lines))
        f.write("struct Line script_lines[SCRIPT_MAX] = {\n")
        for i, (where, event, who, ticks, shown) in enumerate(lines):
            f.write('  {%d, %d, %d, %d, "%s"}%s\n' % (where, event, who, ticks, text(shown), "," if i + 1 < len(lines) else ""))
        f.write("};\n\nint song_count = %d;\n\n" % len(song_lines))
        f.write("struct Line song_lines[SONG_MAX] = {\n")
        if not song_lines:
            f.write('  {0, 0, 0, 0, ""}\n')
        for i, (part, start, who, ticks, shown) in enumerate(song_lines):
            f.write('  {%d, %d, %d, %d, "%s"}%s\n' % (part, start, who, ticks, text(shown), "," if i + 1 < len(song_lines) else ""))
        f.write("};\n")


if __name__ == "__main__":
    main()
