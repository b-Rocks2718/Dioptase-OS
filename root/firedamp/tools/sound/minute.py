#!/usr/bin/env python3
"""Set what the emulator's device played of the scripted minute beside the
same minute rendered on this machine (tools/sound/minute.sh runs both).

    minute.py guest.raw host.wav outdir

The recording runs on the host's clock: it begins with the guest's boot, and
the guest gives the orders of tools/sound/minute.txt by its jiffies, which
follow the host's clock only roughly (and its pictures), so its minute may
last more or less than 60 s of the recording. Each part of the minute is found
by itself: the place in the recording whose loudness over time (every 10 ms)
is most like the rendering's part, searched after the part before. Then, part
by part, the loudness of each; the gaps (runs of at least GAP_MS of zeros,
which the device plays when its ring is empty, where the rendering has
sound: the process of the sound fell behind); the clicks the recording has
and the rendering lacks; and pictures of both in outdir. The two cannot be
the same sample for sample: the guest's effects choose their recordings and
pitches by chance, and its orders come with its pictures.
"""
import os
import sys

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)

import look

GAP_MS = 4
STEP = 0.01                          # s of a step of the envelopes
FLOOR = -80.0                        # dB below which the envelopes count as silence
# The parts of tools/sound/minute.txt, in seconds of the rendering.
PARTS = (("prologue, Marl", 0.0, 7.8), ("title, menu", 7.8, 12.5), ("cinder, walking", 12.5, 23.0),
         ("lamp, Marl, fight", 23.0, 36.0), ("boss", 36.0, 44.0), ("hearth, Marl", 44.0, 50.0),
         ("the Damp, muffle", 50.0, 56.0), ("dawn, Marl", 56.0, 60.0))
# How much longer or shorter than the rendering's a part may last in the
# recording (jiffies against the host's clock).
SLOWEST, FASTEST = 1.7, 0.6
# How far apart in s a click of the recording and one of the rendering may be
# and still be the same: the guest's orders come with its pictures (17 ms),
# and the parts are found to 10 ms.
NEAR = 0.06


def envelope(x, rate):
    """Loudness in dB every STEP seconds, no lower than FLOOR."""
    n = int(STEP * rate)
    k = len(x) // n
    power = np.mean(x[:k * n].reshape(k, n) ** 2, axis=1)
    return np.maximum(10 * np.log10(power + 1e-12), FLOOR)


def best_place(g, h, lo, hi):
    """The step k in lo..hi at which g[k:] is most like h (mean absolute
    difference in dB), with that difference."""
    best, at = None, lo
    for k in range(max(0, lo), min(hi, len(g) - len(h)) + 1):
        d = float(np.mean(np.abs(g[k:k + len(h)] - h)))
        if best is None or d < best:
            best, at = d, k
    return at, best


def loudness(x, rate):
    """Mean power in dB over the 400 ms windows louder than -70 dBFS."""
    rms, _ = look.levels(x, rate, 400)
    loud = rms[rms > -70]
    return 10 * np.log10(np.mean(10 ** (loud / 10))) if len(loud) else -99.0


def peak(x):
    """The largest sample in dBFS."""
    return 20 * np.log10(np.max(np.abs(x), initial=0.0) + 1e-9)


def zero_runs(x, rate):
    """Runs of at least GAP_MS of zeros: (first sample, samples)."""
    zero = np.concatenate(([0], (np.abs(x) < 0.5 / 32768).astype(np.int8), [0]))
    edges = np.flatnonzero(np.diff(zero))
    return [(i, j - i) for i, j in zip(edges[0::2], edges[1::2]) if (j - i) * 1000.0 / rate >= GAP_MS]


def main():
    """Line the recording up with the rendering and print how they differ."""
    if len(sys.argv) != 4:
        sys.exit(__doc__)
    guest, rate = look.read_wav(sys.argv[1])
    host, rate_h = look.read_wav(sys.argv[2])
    outdir = sys.argv[3]
    if rate != rate_h:
        sys.exit("minute: the recording is at %d Hz and the rendering at %d Hz" % (rate, rate_h))
    G, H = envelope(guest, rate), envelope(host, rate)
    s = int(round(1 / STEP))

    # Where each part begins in the recording: the first anywhere, the rest
    # after the one before, as much later as the clocks may differ.
    places = []
    for n, (name, a, b) in enumerate(PARTS):
        h = H[int(a * s):int(b * s)]
        if n == 0:
            lo, hi = 0, len(G) - len(h)
        else:
            since = (a - PARTS[n - 1][1]) * s
            lo, hi = places[-1][0] + int(since * FASTEST), places[-1][0] + int(since * SLOWEST)
        if hi < lo or lo + len(h) > len(G):
            sys.exit("minute: the recording (%.1f s) ends before the part '%s'; did the emulator stop early?"
                     % (len(guest) / float(rate), name))
        places.append(best_place(G, h, lo, hi))
    first = places[0][0] * STEP
    last_end = places[-1][0] * STEP + (PARTS[-1][2] - PARTS[-1][1])
    print("minute: the recording is %.1f s long; the minute runs from %.2f s to %.2f s in it (%.3f s a second of the rendering)"
          % (len(guest) / float(rate), first, last_end, (last_end - first) / PARTS[-1][2]))

    # Host time of each guest sample, through the beginnings of the parts.
    anchors_g = [p * STEP for p, _ in places] + [last_end]
    anchors_h = [a for _, a, _ in PARTS] + [PARTS[-1][2]]

    print("%-20s %8s %8s %9s %9s %9s %9s" % ("part", "at s", "differs", "guest dB", "here dB", "guest pk", "here pk"))
    for n, (name, a, b) in enumerate(PARTS):
        ga = guest[int(anchors_g[n] * rate):int(anchors_g[n + 1] * rate)]
        ha = host[int(a * rate):int(b * rate)]
        print("%-20s %8.2f %8.1f %9.1f %9.1f %9.1f %9.1f" % (name, anchors_g[n], places[n][1],
                                                         loudness(ga, rate), loudness(ha, rate), peak(ga), peak(ha)))

    span = guest[int(first * rate):int(last_end * rate)]
    gaps = []
    for i, k in zero_runs(span, rate):
        if i == 0:
            continue                 # the part is found to 10 ms: silence before its first sample
        t = first + i / float(rate)
        at = np.interp(t, anchors_g, anchors_h)
        around = H[max(0, int((at - 0.05) * s)):int((at + k / float(rate) + 0.05) * s) + 1]
        if len(around) and np.min(around) > -60:
            gaps.append((t, k * 1000.0 / rate, at))
    print("minute: %d gaps of %d ms or more where the rendering has sound%s"
          % (len(gaps), GAP_MS, "".join("\n  at %.2f s of the recording (%.2f s of the minute), %.0f ms" % (t, at, ms)
                                         for t, ms, at in gaps[:12])))

    mine = [(first + t, r) for t, r, _, _ in look.clicks(span, rate)]
    # The rendering's clicks are looked for with a lower threshold, so that an
    # onset that the detector finds in one only just is not counted as new.
    theirs = np.array([t for t, _, _, _ in look.clicks(host, rate, threshold=6.0)])
    alone = [(t, r, float(np.interp(t, anchors_g, anchors_h))) for t, r in mine
             if not len(theirs) or np.min(np.abs(theirs - np.interp(t, anchors_g, anchors_h))) > NEAR]
    print("minute: clicks in the recording %d, in the rendering %d (a lower threshold); with none in the rendering near them %d%s"
          % (len(mine), len(theirs), len(alone),
             "".join("\n  at %.2f s of the recording (%.2f s of the minute), %.0f times the usual" % (t, at, r)
                     for t, r, at in alone[:12])))

    lined = os.path.join(outdir, "minute-guest.wav")
    look.write_wav(lined, span, rate)
    look.picture(lined, os.path.join(outdir, "guest.png"))
    look.picture(sys.argv[2], os.path.join(outdir, "here.png"))
    print("minute: the minute as recorded in %s; pictures guest.png and here.png beside it" % lined)


if __name__ == "__main__":
    main()
