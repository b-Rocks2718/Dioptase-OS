#!/usr/bin/env python3
"""An ear for Marl's voice, which cannot be heard here: renders a line with
the synthesizer (build/host/render, made by render.py) and measures its vowels.

    ear.py line <name or number> [picture.png]
    ear.py all [vowels.png]
    ear.py sung

For each vowel of a line, the formants are measured by linear prediction in
the middle of it and set against two others: what the throat was told
(the frames of speech.py) and what an average man says (Hillenbrand et al.
1995). The first difference is the synthesizer's and the tube's, the second
the rules'. "all" sums this up over every line and draws the vowels as a map
(F2 across, F1 down), where vowels that lie apart can be told apart.
A picture of a line is its spectrogram (look.py). Run tools/sound/voice.py
first: the renderer reads data/voice.dat.

"sung" checks what is sung at dawn (song.sung_plan): each recording is rendered
alone, from a bank in build/ear whose MUSIC_DAWN is only that recording on the
first throat in a dry room, and for each of its notes the pitch is measured in
the middle of the note (cents from the note of the score) and the formants at
the beginning of its vowel (against what the throat was told).
"""
import os
import subprocess
import sys
import tempfile

import numpy as np
from PIL import Image, ImageDraw

HERE = os.path.dirname(os.path.abspath(__file__))
GAME = os.path.dirname(os.path.dirname(HERE))
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.dirname(HERE))

import look
import script
import speech
import stress

START = 0.312                        # s from the order to the first frame (synth.c: WARM - 1 blocks of 8 ms)
RATE = 12500

# Men, Hillenbrand, Getty, Clark and Wheeler (1995): F1, F2, F3 in Hz.
REFERENCE = {
    "IY": (342, 2322, 3000), "IH": (427, 2034, 2684), "EY": (476, 2089, 2691), "EH": (580, 1799, 2605),
    "AE": (588, 1952, 2601), "AA": (768, 1333, 2522), "AO": (652, 997, 2538), "OW": (497, 910, 2459),
    "UH": (469, 1122, 2434), "UW": (378, 997, 2343), "AH": (623, 1200, 2550), "ER": (474, 1379, 1710),
}


def lpc_formants(x, order=12):
    """Formant frequencies of a stretch of voice by linear prediction: the
    roots of the predictor that are narrow enough to be resonances."""
    x = np.append(x[0], x[1:] - 0.9 * x[:-1]) * np.hamming(len(x))
    r = np.correlate(x, x, "full")[len(x) - 1:len(x) + order]
    if r[0] <= 0:
        return []
    a = np.zeros(order + 1)
    a[0] = 1.0
    e = r[0]
    for i in range(1, order + 1):
        k = -(r[i] + np.dot(a[1:i], r[i - 1:0:-1])) / e
        a[1:i + 1] = a[1:i + 1] + k * a[i - 1::-1][:i]
        e *= 1 - k * k
    roots = [z for z in np.roots(a) if z.imag > 0]
    out = []
    for z in roots:
        f = np.angle(z) * RATE / (2 * np.pi)
        bw = -np.log(abs(z)) * RATE / np.pi
        if 150 < f < 4000 and bw < 450:
            out.append(f)
    return sorted(out)


def render(number, path):
    """Render line `number` of the script alone into `path`."""
    renderer = os.path.join(GAME, "build", "host", "render")
    if not os.path.exists(renderer):
        sys.exit("ear: build the renderer first (python3 tools/sound/render.py)")
    subprocess.run(["nice", "-n", "10", renderer, GAME, path, "say", str(number)], check=True,
                   stdout=subprocess.DEVNULL)


def find(line):
    """The number of a line given by its name or its number."""
    names = [n for n, _, _ in script.LINES]
    if line in names:
        return names.index(line)
    return int(line)


def measure(number):
    """Render a line and measure its vowels: a list of (vowel, told, heard,
    reference), each F1 F2 F3 or None."""
    name, left, text = script.LINES[number]
    frames = speech.speak(text, speech.manner(left), stress.FOCUS.get(name, ()), name in stress.AFTERTHOUGHT)
    phones = list(speech.LAST)
    with tempfile.TemporaryDirectory() as tmp:
        path = os.path.join(tmp, "line.wav")
        render(number, path)
        x, rate = look.read_wav(path)
    # To the throat's own rate.
    spec = np.fft.rfft(x)
    spec[len(spec) // 2:] = 0
    x = np.fft.irfft(spec, len(x))[::2]
    out = []
    for name_p, t0, t1 in phones:
        if name_p not in speech.VOWELS or t1 - t0 < 50:
            continue
        mid = (t0 + t1) / 2.0
        k = min(len(frames) - 1, int(round(mid / speech.FRAME_MS)))
        told = (frames[k, 4] * 4.0, frames[k, 5] * 12.0, frames[k, 6] * 16.0)
        a = int((START + mid / 1000.0 - 0.015) * RATE)
        seg = x[a:a + int(0.03 * RATE)]
        found = lpc_formants(seg) if len(seg) > 100 else []
        heard = None
        if len(found) >= 2:
            # The measured formant nearest each told one.
            heard = tuple(min(found, key=lambda f: abs(f - t)) for t in told)
        out.append((name_p, told, heard, REFERENCE.get(name_p)))
    return out, phones, frames


def report(results):
    """A row for every vowel: the formants it was told, those heard, and the
    average man's."""
    rows = []
    for vowel, told, heard, ref in results:
        h = "%4.0f %4.0f %4.0f" % heard if heard else "   -    -    -"
        r = "%4.0f %4.0f" % ref[:2] if ref else "   -    -"
        rows.append("  %-3s told %4.0f %4.0f %4.0f  heard %s  average man %s" % ((vowel,) + told + (h, r)))
    return rows


def errors(results):
    """How far F1 and F2 were heard from what they were told, as fractions, for
    every vowel heard."""
    e1, e2 = [], []
    for _, told, heard, _ in results:
        if heard:
            e1.append(abs(heard[0] - told[0]) / told[0])
            e2.append(abs(heard[1] - told[1]) / told[1])
    return e1, e2


def f0_of(seg, rate, low=60.0, high=420.0):
    """The pitch of a stretch of voice by autocorrelation, refined by a
    parabola through the peak; None where it is not voiced."""
    seg = seg - np.mean(seg)
    n = len(seg)
    spec = np.fft.rfft(seg * np.hanning(n), 2 * n)
    r = np.fft.irfft(np.abs(spec) ** 2)[:n]
    if r[0] <= 0:
        return None
    a, b = int(rate / high), int(rate / low)
    k = a + int(np.argmax(r[a:b]))
    if r[k] < 0.3 * r[0]:
        return None
    y0, y1, y2 = r[k - 1], r[k], r[k + 1]
    d = 0.5 * (y0 - y2) / (y0 - 2 * y1 + y2) if (y0 - 2 * y1 + y2) != 0 else 0.0
    return rate / (k + d)


def sung():
    """Render every sung recording alone and measure its notes: the pitch in
    the middle of each note against the score, and the formants as its vowel
    begins against what the throat was told."""
    import bank
    import effects
    import music
    import song
    import textures
    root = os.path.join(GAME, "build", "ear")
    os.makedirs(os.path.join(root, "data"), exist_ok=True)
    voice = os.path.join(root, "data", "voice.dat")
    if not os.path.exists(voice):
        os.symlink(os.path.join(GAME, "data", "voice.dat"), voice)
    renderer = os.path.join(GAME, "build", "host", "render")
    if not os.path.exists(renderer):
        sys.exit("ear: build the renderer first (python3 tools/sound/render.py build)")
    pieces = music.all_pieces()
    sfx, loops = effects.all_effects(), textures.all_textures()
    beat_ms = 60000.0 / song.DAWN_BPM
    at = 1.5                          # s: after the second in which a new piece fades in
    dry = ((97, 131, 163, 211), 0.1, 0.5, 0.0)
    worst = 0.0
    e1, e2 = [], []
    for k, (text, throat, words, beat, length) in enumerate(song.sung_plan()):
        frames = speech.sing(words, beat_ms, song.sung_style(speech, throat))
        pieces[14] = bank.Piece("sung %d" % k, [bank.Event(at, 1.0, bank.SUNG, k, 0.8, 0)],
                                at + len(frames) * speech.FRAME_MS / 1000.0 + 1.0, None, room=dry)
        bank.pack(pieces, sfx, loops, os.path.join(root, "data", "sound.dat"))
        path = os.path.join(root, "sung-%d.wav" % k)
        subprocess.run(["nice", "-n", "10", renderer, root, path, "piece", "14", "%.2f" % pieces[14].length],
                       check=True, stdout=subprocess.DEVNULL)
        x, rate = look.read_wav(path)
        half = x[::2]
        notes = [(p, b) for _, ns in words for p, b in ns]
        t = speech.SING_LEAD
        cents = []
        for p, beats in notes:
            dur = beats * beat_ms
            a = int((at + (t + 0.3 * dur) / 1000.0) * rate)
            b = int((at + (t + 0.7 * dur) / 1000.0) * rate)
            win = int(0.04 * rate)
            heard = [f0_of(x[i:i + win], rate) for i in range(a, b - win, win // 2)]
            heard = [h for h in heard if h]
            if heard:
                cents.append(1200 * np.log2(np.median(heard) / (440.0 * 2 ** ((p - 69) / 12.0))))
            mid = t + min(0.25 * dur, 120)
            j = min(len(frames) - 1, int(round(mid / speech.FRAME_MS)))
            told = (frames[j, 4] * 4.0, frames[j, 5] * 12.0)
            c = int((at + mid / 1000.0 - 0.015) * RATE)
            found = lpc_formants(half[c:c + int(0.03 * RATE)])
            if len(found) >= 2:
                e1.append(abs(min(found, key=lambda f: abs(f - told[0])) - told[0]) / told[0])
                e2.append(abs(min(found, key=lambda f: abs(f - told[1])) - told[1]) / told[1])
            t += dur
        worst = max([worst] + [abs(c) for c in cents])
        print("%2d throat %d  %-38s %2d notes, %2d heard; pitch off by %3.0f cents at most, %3.0f at the median"
              % (k, throat, text[:38], len(notes), len(cents), max(abs(c) for c in cents), np.median(np.abs(cents))))
    print("sung: pitch at most %.0f cents off; formants against told, median F1 %.0f %%, F2 %.0f %%;"
          " within 15 %%: F1 %.0f %%, F2 %.0f %%"
          % (worst, 100 * np.median(e1), 100 * np.median(e2), 100 * np.mean(np.array(e1) < 0.15),
             100 * np.mean(np.array(e2) < 0.15)))


def main():
    """Carry out the command on the command line (see the top)."""
    if len(sys.argv) >= 3 and sys.argv[1] == "line":
        number = find(sys.argv[2])
        results, phones, frames = measure(number)
        print("%s (%d of voice):" % (script.LINES[number][0], script.LINES[number][1]))
        print("\n".join(report(results)))
        e1, e2 = errors(results)
        if e1:
            print("  heard against told: F1 off by %.0f %% at the median, F2 by %.0f %%" % (100 * np.median(e1), 100 * np.median(e2)))
        if len(sys.argv) > 3:
            with tempfile.TemporaryDirectory() as tmp:
                path = os.path.join(tmp, "line.wav")
                render(number, path)
                look.picture(path, sys.argv[3])
    elif len(sys.argv) >= 2 and sys.argv[1] == "all":
        everything = []
        for number in range(len(script.LINES)):
            results, _, _ = measure(number)
            everything += results
            e1, e2 = errors(results)
            print("%-16s %3d  %2d vowels  F1 %3.0f %%  F2 %3.0f %%" % (script.LINES[number][0], script.LINES[number][1],
                                                                      len(results), 100 * np.median(e1) if e1 else -1,
                                                                      100 * np.median(e2) if e2 else -1))
        e1, e2 = errors(everything)
        print("all: %d vowels; heard against told, median F1 off by %.0f %%, F2 by %.0f %%; within 15 %%: F1 %.0f %%, F2 %.0f %%"
              % (len(everything), 100 * np.median(e1), 100 * np.median(e2), 100 * np.mean(np.array(e1) < 0.15),
                 100 * np.mean(np.array(e2) < 0.15)))
        if len(sys.argv) > 2:
            vowel_map(everything, sys.argv[2])
    elif len(sys.argv) >= 2 and sys.argv[1] == "sung":
        sung()
    else:
        sys.exit(__doc__)


def vowel_map(results, out):
    """F2 across (from 2500 on the left to 700 Hz), F1 down (250 to 900 Hz):
    each vowel heard as a dot, the average man's as its name."""
    w, h = 900, 600
    img = Image.new("RGB", (w, h), (16, 16, 20))
    d = ImageDraw.Draw(img)

    def at(f1, f2):
        """Where formants f1 and f2 go in the picture."""
        return (40 + (2500 - f2) / 1800.0 * (w - 80), 30 + (f1 - 250) / 650.0 * (h - 60))
    colours = {}
    palette = [(250, 200, 60), (120, 180, 250), (240, 110, 90), (130, 220, 140), (220, 140, 240), (250, 250, 250),
               (160, 230, 230), (250, 160, 60), (180, 180, 120), (200, 120, 160), (120, 140, 250), (250, 120, 200)]
    for i, v in enumerate(sorted(REFERENCE)):
        colours[v] = palette[i % len(palette)]
    for vowel, told, heard, ref in results:
        if heard and vowel in colours:
            x, y = at(heard[0], heard[1])
            d.ellipse([x - 2, y - 2, x + 2, y + 2], fill=colours[vowel])
    for v, (f1, f2, _) in REFERENCE.items():
        x, y = at(f1, f2)
        d.text((x - 6, y - 6), v, fill=colours[v])
        d.rectangle([x - 8, y - 8, x + 14, y + 8], outline=colours[v])
    for f2 in (2500, 2000, 1500, 1000):
        x, _ = at(250, f2)
        d.text((x, h - 20), "F2 %d" % f2, fill=(160, 160, 160))
    for f1 in (300, 500, 700, 900):
        _, y = at(f1, 2500)
        d.text((2, y), "%d" % f1, fill=(160, 160, 160))
    img.save(out)


if __name__ == "__main__":
    main()
