#!/usr/bin/env python3
"""Measure the music of data/sound.dat, since it cannot be heard here.

    balance.py [piece...]        all pieces of sound.h, or those numbers

Each piece is rendered by build/host/render (tools/host/render.c) three ways:
exploring (danger 0), in full danger, and with danger swinging (in at an odd
moment, out, half of it, in again), each a little longer than the piece so that
it goes round its loop. For each the table has:

- loudness: the mean power of 400 ms windows where there is sound (dB), and
  the peak; the levels the pieces are balanced to are in pieces_first.py;
- sounds: how many recordings were mixed in a block, on average and at most;
  the cost on core 0 grows with them (about 0.22 million instructions a
  second for each);
- clicks (look.clicks) that are neither just after a sound began nor just
  after the first or second echo of one in the piece's room; the moment the
  piece loops and the moments danger moves are listed when a click is near.

Pieces that are not in the bank yet are skipped.
"""
import os
import struct
import subprocess
import sys

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
GAME = os.path.dirname(os.path.dirname(HERE))
sys.path.insert(0, HERE)

import look

NAMES = {1: "title", 2: "cinder", 3: "rootwell", 4: "cistern", 5: "rime", 6: "foundry", 7: "salt",
         8: "damp", 9: "hearth", 10: "machines", 11: "beasts", 12: "sorrow", 13: "last fight",
         14: "dawn", 15: "deep", 16: "prologue"}
ROOM_RATE = 6250
BLOCK_SECONDS = 0.008
EXCUSE = 0.015                       # s after a beginning or an echo of one in which a click is its edge


def pieces():
    """{number: (seconds, again in s or None, room delays in s)} from the bank."""
    data = open(os.path.join(GAME, "data", "sound.dat"), "rb").read()
    head = struct.unpack("<13i", data[:52])
    count, piece_at = head[3], head[9]
    out = {}
    for i in range(count):
        row = struct.unpack("<25i", data[piece_at + 100 * i:piece_at + 100 * i + 100])
        first, events, blocks, again = row[0], row[1], row[2], row[3]
        delays = row[18:22]
        if events > 0:
            out[i] = (blocks * BLOCK_SECONDS, again * BLOCK_SECONDS if again >= 0 else None,
                      [d / ROOM_RATE for d in delays if d > 0])
    return out


def render(args, path, onsets):
    """Render with tools/host/render.c (`args` after the output path) into
    `path`, writing the beginnings of sounds to `onsets`; the sounds mixed on
    average and at most."""
    renderer = os.path.join(GAME, "build", "host", "render")
    if not os.path.exists(renderer):
        sys.exit("balance: build the renderer first (tools/sound/render.py)")
    env = dict(os.environ, RENDER_ONSETS=onsets)
    out = subprocess.run(["nice", "-n", "10", renderer, GAME, path] + args, check=True, env=env,
                         stdout=subprocess.PIPE, universal_newlines=True).stdout
    words = out.splitlines()[0].split()
    average = float(words[words.index("sounds") - 1])
    most = int(words[-1])
    return average, most


def excused(onsets, delays):
    """Moments after which a click may be a beginning or its echo."""
    echoes = [0.0] + list(delays) + [a + b for i, a in enumerate(delays) for b in delays[i:]]
    return np.sort(np.array([o + e for o in onsets for e in echoes]))


def stray_clicks(path, onsets_path, delays):
    """Loudness, peak, number of clicks, and the clicks that no beginning of a
    sound or its echo explains, of the WAV at `path`."""
    x, rate = look.read_wav(path)
    onsets = look.read_onsets(onsets_path)
    found = look.clicks(x, rate)
    free = excused(onsets, delays)
    stray = []
    for t, ratio, size, _ in found:
        k = np.searchsorted(free, t + 0.001) - 1
        if k < 0 or t - free[k] > EXCUSE:
            stray.append((t, ratio, size))
    rms, _ = look.levels(x, rate, 400)
    loud = rms[rms > -70]
    loudness = 10 * np.log10(np.mean(10 ** (loud / 10))) if len(loud) else -99.0
    peak = 20 * np.log10(np.max(np.abs(x)) + 1e-9)
    return loudness, peak, len(found), stray


def main():
    """Measure the pieces named on the command line (all by default), each as
    it is to be heard, and print a row for each."""
    wanted = [int(a) for a in sys.argv[1:]] or sorted(NAMES)
    table = pieces()
    tmp = os.path.join(GAME, "build", "balance")
    os.makedirs(tmp, exist_ok=True)
    print("%-11s %-8s %7s %6s %13s %7s  %s" % ("piece", "how", "loud dB", "peak", "sounds", "clicks", "stray clicks"))
    for n in wanted:
        if n not in table:
            continue
        seconds, again, delays = table[n]
        span = seconds + 6.0
        swing = os.path.join(tmp, "swing.txt")
        moves = [(0.0, 0), (span * 0.23, 256), (span * 0.47, 0), (span * 0.61, 128), (span * 0.79, 256)]
        with open(swing, "w") as f:
            f.write("0 music %d\n" % n)
            for t, d in moves:
                f.write("%.3f danger %d\n" % (t, d))
            f.write("%.3f end\n" % span)
        for how, args in (("explore", ["piece", str(n), "%.2f" % span, "0"]),
                          ("danger", ["piece", str(n), "%.2f" % span, "256"]),
                          ("swing", ["timeline", swing])):
            wav = os.path.join(tmp, "%d-%s.wav" % (n, how))
            average, most = render(args, wav, wav + ".onsets")
            loudness, peak, count, stray = stray_clicks(wav, wav + ".onsets", delays)
            notes = []
            for t, ratio, size in stray[:6]:
                near = []
                if abs(t - seconds) < 0.2:
                    near.append("the loop")
                if how == "swing" and any(abs(t - m) < 1.0 for m, _ in moves[1:]):
                    near.append("danger moved")
                notes.append("%.2f s (%.0fx, %.0f dB%s)" % (t, ratio, 20 * np.log10(size),
                                                           ", " + " and ".join(near) if near else ""))
            print("%-11s %-8s %7.1f %6.1f %6.1f / %3d %7d  %s" % (NAMES[n] if how == "explore" else "", how, loudness,
                                                             peak, average, most, count,
                                                             ", ".join(notes) if notes else "none"))
    print("(the WAVs are in %s)" % tmp)


if __name__ == "__main__":
    main()
