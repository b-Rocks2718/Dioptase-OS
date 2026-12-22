"""Write data/voice.dat, what IDLE's throat does for every line, and script.c,
the lines with the time each one takes.

    python3 tools/gen_voice.py

voice.dat: a magic number, the number of recordings, and for each where it is
in the file and its number of frames; then the recordings, packed as voice.c
describes. First come the lines of tools/script.py, then those of the song,
then the other voices of the song (song.HARMONY).
"""
import os
import struct
import sys

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import script
import song
import speech

MAGIC = 0x43494F56                   # "VOIC"
ORDER = [0, 4, 5, 6, 2, 3, 13, 1, 7, 8, 9, 10, 11, 12, 14, 15, 16, 17]
# How far each number of a frame may be off before it is worth writing down.
SLACK = np.array([6, 0, 0, 0, 0, 0, 0, 2, 2, 2, 0, 0, 0, 0, 0, 0, 0, 0])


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


def recordings():
    """Frames of everything, in the order of the file."""
    out = []
    for chamber, event, line in script.SCRIPT:
        out.append(speech.speak(script.spoken(line), script.manner(chamber, event, line)))
    for part in song.parts():
        out.append(speech.sing(part, song.BEAT_MS, song.MANNER))
    return out


def main():
    all_frames = recordings()
    packed = [pack(f) for f in all_frames]
    at = 8 + 8 * len(packed)
    head = struct.pack("<ii", MAGIC, len(packed))
    for f, p in zip(all_frames, packed):
        head += struct.pack("<ii", at, len(f))
        at += len(p)
    with open(os.path.join(HERE, "..", "data", "voice.dat"), "wb") as f:
        f.write(head + b"".join(packed))
    ticks = [int(len(f) * speech.FRAME_MS * 60 / 1000) for f in all_frames]
    sung = []
    for bar, notes, _ in song.SONG:
        words, up = song.syllables(notes)
        beats = sum(b for _, ns in words for _, b in ns)
        sung.append((int(song.start_ms(bar, up) * 0.06), int(beats * song.BEAT_MS * 0.06)))
    script.write_c(os.path.join(HERE, "..", "script.c"), ticks[:len(script.SCRIPT)], sung)
    print("%d lines, %d s spoken, %d s sung, %d bytes" % (len(script.SCRIPT), sum(ticks[:len(script.SCRIPT)]) / 60, sum(ticks[len(script.SCRIPT):]) / 60, at))


if __name__ == "__main__":
    main()
