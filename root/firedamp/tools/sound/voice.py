#!/usr/bin/env python3
"""Write data/voice.dat, everything Marl says and sings, and script.h and
script.c, the numbers, subtitles and lengths of the lines of the tubes.

    python3 tools/sound/voice.py

One run does it all, from whatever texts there are: whenever tools/script.py
changes, and whenever the advice of a map does (the lines "say goal-N ..." of
data/0.map .. data/7.map, which tools/mapN.py writes with m.advice). It takes
a few seconds. Words that lexicon.txt does not have are guessed from their
letters (letters.py) and listed, and so are the marks of stress.py for words
that are no longer in their line; tools/check.py voice fails if a map's advice
is not in voice.dat as it is now.

voice.dat (voice.h): VOICE_MAGIC; how many recordings there are, how many of
them are lines of the tubes and how many sung; for each map, which recording
is the first of its advice and how many it has; and for each recording its
offset in the file, its number of frames and the sum of its text (num_sum in
num.c; 0 for the sung ones); then the frames, of which only what changes is
written down (voice.c). The lines of the tubes come in the order of
tools/script.py, the sung ones (song.sung_lines) after them, and then the
advice, map by map, each map's in the order of its goals.

script.h keeps the names the game used before there was a voice: SAYS,
script_text and script_name.
"""
import os
import re
import struct
import sys

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
GAME = os.path.dirname(os.path.dirname(HERE))
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.dirname(HERE))

import script
import song
import speech
import stress

MAGIC = 0x3452414D                   # "MAR4": frames of 20 numbers, sums, advice by map (voice.h)
MAPS = 8                             # data/0.map .. data/7.map (voice.h, VOICE_MAPS)
ORDER = [0, 4, 5, 6, 2, 3, 13, 1, 7, 8, 9, 10, 11, 12, 14, 15, 16, 17, 18, 19]
# How far each number of a frame may be off before it is worth writing down.
SLACK = np.array([6, 0, 0, 0, 0, 0, 0, 2, 2, 2, 0, 0, 0, 0, 0, 0, 0, 0, 4, 0])
WARM_MS = 160                        # from the order to the first word (synth.c, WARM)


def pack(frames):
    """A recording in the format of voice.c."""
    out = bytearray()
    now = np.zeros(20, int)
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


def text_sum(text):
    """num_sum of num.c: the 32-bit FNV-1a of the bytes of a text."""
    h = 0x811C9DC5
    for b in text:
        h = ((h ^ b) * 16777619) & 0xFFFFFFFF
    return h


def parted(text):
    """A piece of advice as the map screen gives it to whoever asks once, and
    then again: its first sentence, and all that comes after it (word_sentence
    in words.c, tools/check.py); or the text alone if it is one sentence."""
    m = re.match(rb".*?[.?!](?= )", text, re.S)
    return [m.group(0), text[m.end() + 1:]] if m else [text]


def advice(number):
    """The advice of map `number`: the two parts of the text of each line "say
    goal-N ...", as bytes exactly as land.c keeps them (from the first letter
    after the name to the end of the line, without its carriage return), in the
    order of N; the same part only once."""
    path = os.path.join(GAME, "data", "%d.map" % number)
    if not os.path.exists(path):
        return []
    found = []
    with open(path, "rb") as f:
        for line in f.read().split(b"\n"):
            head = line.lstrip(b" ")
            if not head.startswith(b"say "):
                continue
            rest = head[4:].lstrip(b" ")
            name, _, text = rest.partition(b" ")
            m = re.match(rb"goal-(\d+)$", name.split(b"\r")[0])
            if not m:
                continue
            text = text.lstrip(b" ").split(b"\r")[0]
            found.append((int(m.group(1)), text))
    parts = [p for _, t in sorted(found, key=lambda g: g[0]) for p in parted(t) if p]
    return list(dict.fromkeys(parts))


# The lines of each stratum in tools/script.py begin with these; how much of
# Marl's voice is left when Wick arrives there (the first of them) is how the
# advice of that stratum is said.
STRATUM_LINES = ("prologue-", "cinder-", "root-", "cistern-", "rime-", "slag-", "salt-", "damp-")

# Advice is said beside Wick, not announced down a tube: a little quicker (the
# rate is how much longer than usual each sound lasts), with smaller accents
# from a lower start, and shorter pauses; but with the same melody and breath,
# so that it never sounds bored, or read off a list.
ADVICE_RATE = 0.85
ADVICE_ACCENT = 0.85
ADVICE_TOP = 0.2                     # of the way from the top of the melody down to its low end
ADVICE_STOP = 0.65
ADVICE_COMMA = 0.75
ADVICE_INHALE = 0.8


def advice_style(number):
    """The manner of the advice of map `number` (speech.manner, then more
    matter-of-fact)."""
    left = next((l for name, l, _ in script.LINES if name.startswith(STRATUM_LINES[number])), 100)
    st = speech.manner(left)
    st["high"] -= (st["high"] - st["low"]) * ADVICE_TOP
    st["rate"] *= ADVICE_RATE
    st["accent"] *= ADVICE_ACCENT
    st["stop"] = int(st["stop"] * ADVICE_STOP)
    st["comma"] = int(st["comma"] * ADVICE_COMMA)
    st["inhale"] *= ADVICE_INHALE
    return st


def constant(name):
    """The name of a line as a C constant: cinder-lamp-1 is SAY_CINDER_LAMP_1."""
    return "SAY_" + re.sub(r"[^A-Z0-9]", "_", name.upper())


def c_string(text):
    """text as a C string literal."""
    return '"' + text.replace("\\", "\\\\").replace('"', '\\"') + '"'


def spoken():
    """Frames of every line of the script, and the marks of stress.py that
    did not find their word."""
    out = []
    lost = []
    for name, left, text in script.LINES:
        focus = stress.FOCUS.get(name, ())
        words = set(w for part, _ in speech.phrases(text) for w in part)
        lost += ["%s: %s" % (name, w) for w in focus if w not in words]
        out.append(speech.speak(text, speech.manner(left), focus, name in stress.AFTERTHOUGHT))
    return out, lost


def write_header(path, names, sung):
    """Write script.h: the numbers of the lines by name and what the game may
    read of them."""
    with open(path, "w") as f:
        f.write("#ifndef FIREDAMP_SCRIPT_H\n#define FIREDAMP_SCRIPT_H\n\n")
        f.write("/* What Marl says: generated from tools/script.py by tools/sound/voice.py; do not\n"
                " * edit. sound_say takes the numbers. script_text is what the subtitle shows,\n"
                " * script_name the name of the line in tools/script.py, and say_ticks how long\n"
                " * the line sounds in 1/60 s, counting the crackle of the tube before the\n"
                " * first word.\n"
                " *\n"
                " * What is sung at dawn is part of MUSIC_DAWN, not of sound_say: sung_text\n"
                " * is each line of the tune, sung_at when it begins and sung_ticks how long\n"
                " * it lasts, in 1/60 s from the moment MUSIC_DAWN begins. */\n\n")
        width = max(len(constant(n)) for n in names) + 1
        for i, n in enumerate(names):
            f.write("#define %-*s %d\n" % (width, constant(n), i))
        f.write("#define %-*s %d\n\n" % (width, "SAYS", len(names)))
        f.write("extern char* script_text[%d];\nextern char* script_name[%d];\nextern int say_ticks[%d];\n\n"
                % ((len(names),) * 3))
        f.write("#define SUNG_LINES %d\n" % len(sung))
        if sung:
            f.write("extern char* sung_text[%d];\nextern int sung_at[%d];\nextern int sung_ticks[%d];\n"
                    % ((len(sung),) * 3))
        f.write("\n#endif\n")


def write_source(path, names, texts, ticks, sung):
    """Write script.c: the text, name and length of every line, and the sung
    lines' subtitles."""
    with open(path, "w") as f:
        f.write("/* What Marl says: generated from tools/script.py by tools/sound/voice.py; do not\n"
                " * edit. See script.h. */\n#include \"script.h\"\n\n")
        f.write("char* script_text[%d] = {\n" % len(texts))
        f.write(",\n".join("  " + c_string(t) for t in texts) + "\n};\n\n")
        f.write("char* script_name[%d] = {\n" % len(names))
        f.write(",\n".join("  " + c_string(n) for n in names) + "\n};\n\n")
        f.write("int say_ticks[%d] = {\n" % len(ticks))
        for i in range(0, len(ticks), 12):
            f.write("  " + ", ".join("%d" % t for t in ticks[i:i + 12]) + ("," if i + 12 < len(ticks) else "") + "\n")
        f.write("};\n")
        if sung:
            f.write("\nchar* sung_text[%d] = {\n" % len(sung))
            f.write(",\n".join("  " + c_string(t) for t, _, _ in sung) + "\n};\n\n")
            f.write("int sung_at[%d] = {%s};\n" % (len(sung), ", ".join("%d" % a for _, a, _ in sung)))
            f.write("int sung_ticks[%d] = {%s};\n" % (len(sung), ", ".join("%d" % b for _, _, b in sung)))


def main():
    """Make the frames of every line, sung line and piece of advice, pack them
    into data/voice.dat, and write script.h and script.c."""
    frames, lost = spoken()
    sung_frames, sung = song.sung_lines(speech)
    sums = [text_sum(t.encode()) for _, _, t in script.LINES] + [0] * len(sung_frames)
    advised = []                     # frames of the advice, map by map
    ranges = []                      # the first recording of each map's advice, and how many
    for number in range(MAPS):
        texts = advice(number)
        ranges.append((len(frames) + len(sung_frames) + len(advised), len(texts)))
        style = advice_style(number)
        for text in texts:
            advised.append(speech.speak(text.decode("utf-8", "replace"), style))
            sums.append(text_sum(text))
    everything = frames + sung_frames + advised
    packed = [pack(f) for f in everything]
    at = 16 + 8 * MAPS + 12 * len(packed)
    head = struct.pack("<iiii", MAGIC, len(packed), len(frames), len(sung_frames))
    for first, count in ranges:
        head += struct.pack("<ii", first, count)
    for f, p, h in zip(everything, packed, sums):
        head += struct.pack("<iiI", at, len(f), h)
        at += len(p)
    with open(os.path.join(GAME, "data", "voice.dat"), "wb") as f:
        f.write(head + b"".join(packed))
    ticks = [int(round((WARM_MS + len(f) * speech.FRAME_MS) * 60 / 1000.0)) for f in frames]
    names = [n for n, _, _ in script.LINES]
    write_header(os.path.join(GAME, "script.h"), names, sung)
    write_source(os.path.join(GAME, "script.c"), names, [t for _, _, t in script.LINES], ticks, sung)
    print("voice: %d lines, %.0f s spoken, %d recordings sung, %d bytes" % (len(frames), sum(ticks) / 60.0, len(sung_frames), at))
    if advised:
        seconds = sum(len(f) for f in advised) * speech.FRAME_MS / 1000.0
        print("voice: advice of maps %s: %d pieces, %.0f s, %d bytes" % (
            " ".join("%d:%d" % (n, c) for n, (_, c) in enumerate(ranges) if c), len(advised), seconds,
            sum(len(p) for p in packed[len(frames) + len(sung_frames):])))
    if speech.GUESSED:
        print("voice: not in lexicon.txt, said by the rules of letters.py (check them, then run lexicon.py):")
        for w, p in sorted(speech.GUESSED.items()):
            print("    %s %s" % (w, " ".join(p)))
    if lost:
        print("voice: marks of stress.py whose word is not in the line: " + ", ".join(lost))


if __name__ == "__main__":
    main()
