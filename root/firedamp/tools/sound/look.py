#!/usr/bin/env python3
"""Look at sound, since it cannot be heard here: pictures and numbers of WAV
files that tools/host/render.c (or the emulator's --audio-capture) made.

    look.py picture in.wav out.png [from to]   spectrogram over a level plot
    look.py numbers in.wav...                  peak, loudness, clicks
    look.py pitch in.wav from to               the strongest pitches there

The spectrogram has a log scale of frequency from 40 Hz to 12.5 kHz; the
level plot under it shows the loudness in 50 ms (rms, dBFS) and the peak.
Clicks are samples that the signal's own recent past cannot explain, far more
than the samples around them (a step or a spike, which the ear hears as a
tick); with in.wav.onsets next to it (tools/host/render.c writes it when asked),
those just after a sound began are told apart from the rest.
"""
import os
import struct
import sys

import numpy as np
from PIL import Image, ImageDraw


def read_wav(path):
    """Samples in -1..1 and the rate of a 16-bit mono WAV, or raw 16-bit
    little-endian samples at 25 kHz (what --audio-capture writes)."""
    data = open(path, "rb").read()
    if data[:4] != b"RIFF":
        return np.frombuffer(data[:len(data) // 2 * 2], "<i2").astype(float) / 32768.0, 25000
    rate = struct.unpack("<I", data[24:28])[0]
    channels = struct.unpack("<H", data[22:24])[0]
    at = 12
    while at < len(data) - 8:
        tag, size = data[at:at + 4], struct.unpack("<I", data[at + 4:at + 8])[0]
        if tag == b"data":
            x = np.frombuffer(data[at + 8:at + 8 + size], "<i2").astype(float) / 32768.0
            return x[::channels], rate
        at += 8 + size
    raise ValueError("%s: a WAV file without data" % path)


def write_wav(path, x, rate):
    """x in -1..1 as a 16-bit mono WAV."""
    q = np.clip(np.round(np.asarray(x) * 32767), -32768, 32767).astype("<i2")
    with open(path, "wb") as f:
        f.write(b"RIFF" + struct.pack("<I", 36 + 2 * len(q)) + b"WAVEfmt " + struct.pack("<IHHIIHH", 16, 1, 1, rate, rate * 2, 2, 16)
                + b"data" + struct.pack("<I", 2 * len(q)) + q.tobytes())


def colour(v):
    """0..1 to a colour from black through purple and orange to pale yellow."""
    stops = np.array([[0, 0, 0], [40, 10, 80], [140, 30, 110], [230, 90, 40], [250, 200, 60], [255, 255, 220]], float)
    v = np.clip(v, 0, 1) * (len(stops) - 1)
    i = np.minimum(v.astype(int), len(stops) - 2)
    f = (v - i)[..., None]
    return (stops[i] * (1 - f) + stops[i + 1] * f).astype(np.uint8)


def levels(x, rate, ms=50):
    """Loudness (rms) and peak in dBFS of every `ms` milliseconds."""
    k = max(1, int(rate * ms / 1000))
    m = len(x) // k
    seg = x[:m * k].reshape(m, k)
    rms = 20 * np.log10(np.sqrt(np.mean(seg ** 2, axis=1)) + 1e-9)
    peak = 20 * np.log10(np.max(np.abs(seg), axis=1) + 1e-9)
    return rms, peak


def picture(path, out, start=None, stop=None, width=1400, height=360):
    """A spectrogram of the WAV at `path` (from `start` to `stop` seconds) over
    its levels, saved as the PNG `out`."""
    x, rate = read_wav(path)
    a = int((start or 0) * rate)
    b = int(stop * rate) if stop is not None else len(x)
    x = x[a:b]
    win = 2048
    hop = max(64, (len(x) - win) // width + 1)
    frames = max(1, (len(x) - win) // hop + 1)
    w = np.hanning(win)
    spec = np.empty((frames, win // 2 + 1))
    for i in range(frames):
        seg = x[i * hop:i * hop + win]
        if len(seg) < win:
            seg = np.pad(seg, (0, win - len(seg)))
        spec[i] = np.abs(np.fft.rfft(seg * w)) / (win / 4)
    db = 20 * np.log10(spec + 1e-9)
    freqs = np.arange(win // 2 + 1) * rate / win
    rows = np.geomspace(40, rate / 2, height)[::-1]
    img = np.empty((height, frames))
    for r, f in enumerate(rows):
        img[r] = db[:, min(len(freqs) - 1, int(round(f * win / rate)))]
    rgb = colour((img + 100) / 100)
    level_h = 140
    canvas = Image.new("RGB", (frames + 60, height + level_h + 40), (16, 16, 20))
    canvas.paste(Image.fromarray(rgb), (50, 10))
    d = ImageDraw.Draw(canvas)
    for f in (50, 100, 200, 500, 1000, 2000, 5000, 10000):
        if f < rate / 2:
            y = 10 + int(np.argmin(np.abs(rows - f)))
            d.line([(44, y), (50, y)], fill=(200, 200, 200))
            d.text((2, y - 6), "%gk" % (f / 1000) if f >= 1000 else "%d" % f, fill=(200, 200, 200))
    rms, pk = levels(x, rate)
    top = height + 20
    for db_line in (0, -12, -24, -36, -48, -60):
        y = top + int(-db_line / 60 * level_h)
        d.line([(50, y), (50 + frames, y)], fill=(50, 50, 60))
        d.text((10, y - 6), "%d" % db_line, fill=(160, 160, 160))
    xs = 50 + np.arange(len(rms)) * frames / max(1, len(rms))
    for series, fill in ((pk, (120, 120, 200)), (rms, (250, 200, 60))):
        ys = top + np.clip(-series / 60, 0, 1) * level_h
        d.line(list(zip(xs.tolist(), ys.tolist())), fill=fill, width=1)
    seconds = len(x) / rate
    step = 1 if seconds <= 20 else 5 if seconds <= 120 else 15
    for s in np.arange(0, seconds, step):
        px = 50 + int(s * rate / hop)
        d.line([(px, top + level_h), (px, top + level_h + 5)], fill=(200, 200, 200))
        d.text((px + 2, top + level_h + 6), "%g" % (s + (start or 0)), fill=(200, 200, 200))
    canvas.save(out)


def levinson(r, order):
    """The predictor a (a[0] = 1) whose error sum(a[k] * y[n - k]) is least, from
    the autocorrelation r[0..order]."""
    a = np.zeros(order + 1)
    a[0] = 1.0
    err = r[0] * (1 + 1e-9)
    for i in range(1, order + 1):
        k = -(r[i] + np.dot(a[1:i], r[i - 1:0:-1])) / err
        a[1:i] = a[1:i] + k * a[i - 1:0:-1]
        a[i] = k
        err *= 1 - k * k
        if err <= 0:
            break
    return a


def residual(y, order=12, frame=256):
    """What a linear predictor fitted to each 20 ms of y cannot explain from
    the signal's own past: a smooth tone, however bright, leaves little, while
    a step or a spike shows up whole."""
    e = np.zeros_like(y)
    w = np.hanning(frame)
    hop = frame // 2
    for s in range(0, max(1, len(y) - frame + 1), hop):
        seg = y[s:s + frame]
        if len(seg) < frame:
            break
        sw = seg * w
        r = np.array([np.dot(sw[:frame - k], sw[k:]) for k in range(order + 1)])
        lo = s + frame // 4 if s > 0 else 0
        hi = s + 3 * frame // 4 if s + frame + hop <= len(y) else len(y)
        if r[0] <= 1e-12:
            continue
        a = levinson(r, order)
        ext = np.concatenate([np.zeros(max(0, order - lo)), y[max(0, lo - order):hi]])
        e[lo:hi] = np.convolve(ext, a, "valid")
    return e


def clicks(x, rate, onsets=None, threshold=10.0, floor=-54.0):
    """Clicks: samples where the error of a linear predictor (residual) is far
    above its usual size there and above `floor` dBFS. The synthesizer makes
    everything at half the rate of the device and adds the samples in between
    by straight lines, so at 25 kHz only every other sample is looked at.
    Returns (second, size against the usual, size, at_beginning): at_beginning
    when it lies within 15 ms after one of `onsets` (seconds at which sounds
    began), where a click may well be a struck note's first edge."""
    step = 2 if rate == 25000 else 1
    y = x[1::step] if step == 2 else x
    r = rate // step
    e = np.abs(residual(y))
    blk = 64
    m = len(e) // blk
    if m < 5:
        return []
    med = np.median(e[:m * blk].reshape(m, blk), axis=1)
    pad = np.concatenate([med[:2], med, med[-2:]])
    usual = (pad[:-4] + pad[1:-3] + pad[2:-2] + pad[3:-1] + pad[4:]) / 5 * 1.4826 + 1e-7
    usual = np.repeat(usual, blk)
    e = e[:m * blk]
    ratio = e / usual
    idx = np.where((ratio > threshold) & (e > 10 ** (floor / 20)))[0]
    on = np.sort(np.asarray(onsets if onsets is not None else [], float))
    out = []
    last = -r
    for i in idx:
        if i - last <= r // 50:
            continue
        last = i
        t = i / r
        k = np.searchsorted(on, t + 0.001) - 1
        at_beginning = k >= 0 and t - on[k] <= 0.015
        out.append((t, float(ratio[i]), float(e[i]), bool(at_beginning)))
    return out


def read_onsets(path):
    """Seconds, one a line, as tools/host/render.c writes them (RENDER_ONSETS)."""
    return [float(line) for line in open(path) if line.strip()]


def numbers(path, onsets_path=None):
    """Print peak, loudness and clicks of the WAV at `path`, the clicks just
    after a beginning of a sound apart when `onsets_path` lists them."""
    x, rate = read_wav(path)
    rms, pk = levels(x, rate, 400)
    loud = rms[rms > -70]
    print("%s: %.1f s at %d Hz; peak %.1f dBFS; %d samples at full scale; loudness %.1f dBFS (mean of 400 ms "
          "above -70), loudest 400 ms %.1f" % (path, len(x) / rate, rate, 20 * np.log10(np.max(np.abs(x)) + 1e-9),
                                               int(np.sum(np.abs(x) >= 32767 / 32768.0)),
                                               10 * np.log10(np.mean(10 ** (loud / 10))) if len(loud) else -99,
                                               np.max(rms) if len(rms) else -99))
    onsets = read_onsets(onsets_path) if onsets_path else None
    found = clicks(x, rate, onsets)
    elsewhere = [c for c in found if not c[3]]
    if onsets is None:
        print("  %d clicks%s" % (len(found), ": " + ", ".join("%.3f s (%.0fx, %.0f dBFS)" % (t, q, 20 * np.log10(v))
                                                             for t, q, v, _ in found[:12]) if found else ""))
    else:
        print("  %d clicks: %d where sounds began, %d elsewhere%s"
              % (len(found), len(found) - len(elsewhere), len(elsewhere),
                 ": " + ", ".join("%.3f s (%.0fx, %.0f dBFS)" % (t, q, 20 * np.log10(v))
                                  for t, q, v, _ in elsewhere[:12]) if elsewhere else ""))
    return found


def pitch(path, start, stop):
    """Print the strongest peaks of the spectrum between `start` and `stop`
    seconds, as frequencies and note names."""
    x, rate = read_wav(path)
    seg = x[int(start * rate):int(stop * rate)]
    n = 1 << int(np.ceil(np.log2(len(seg) * 4)))
    spec = np.abs(np.fft.rfft(seg * np.hanning(len(seg)), n))
    f = np.arange(len(spec)) * rate / n
    order = np.argsort(spec)[::-1]
    peaks = []
    for i in order:
        if spec[i] < spec[order[0]] * 0.05 or len(peaks) >= 8:
            break
        if all(abs(f[i] - p) > 8 for p, _ in peaks) and f[i] > 25:
            # Refine by the parabola through the three bins.
            a, b, c = spec[i - 1], spec[i], spec[i + 1]
            d = 0.5 * (a - c) / (a - 2 * b + c) if (a - 2 * b + c) != 0 else 0
            peaks.append((f[i] + d * rate / n, b))
    for fr, a in peaks:
        midi = 69 + 12 * np.log2(fr / 440.0)
        name = ["C", "C#", "D", "Eb", "E", "F", "F#", "G", "Ab", "A", "Bb", "B"][int(round(midi)) % 12]
        print("  %8.1f Hz  %-3s%d %+5.0f cents  %.3f" % (fr, name, int(round(midi)) // 12 - 1,
                                                       100 * (midi - round(midi)), a / peaks[0][1]))


def main():
    """Carry out the command on the command line (see the top)."""
    if len(sys.argv) >= 4 and sys.argv[1] == "picture":
        a = float(sys.argv[4]) if len(sys.argv) > 4 else None
        b = float(sys.argv[5]) if len(sys.argv) > 5 else None
        picture(sys.argv[2], sys.argv[3], a, b)
    elif len(sys.argv) >= 3 and sys.argv[1] == "numbers":
        for p in sys.argv[2:]:
            numbers(p, p + ".onsets" if os.path.exists(p + ".onsets") else None)
    elif len(sys.argv) >= 5 and sys.argv[1] == "pitch":
        pitch(sys.argv[2], float(sys.argv[3]), float(sys.argv[4]))
    else:
        sys.exit(__doc__)


if __name__ == "__main__":
    main()
