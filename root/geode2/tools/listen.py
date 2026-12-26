"""Offline renderer and acoustic analyzer for GEODE 2 sound.

    python tools/listen.py build                       compile build/host/listen
    python tools/listen.py piece N SEC OUT.wav [MASK [ROOM]]
    python tools/listen.py moments OUT.wav [WORLD]     all 10 musical moments in sequence
    python tools/listen.py effects OUT.wav [LIST.txt]  all 93 effects in sequence with timestamps
    python tools/listen.py round1 DIR                  render Round 1 showcase WAVs into DIR
    python tools/listen.py all DIR                     render every piece (layers blooming) + moments + effects
    python tools/listen.py picture IN.wav OUT.png [FROM TO]
    python tools/listen.py loudness IN.wav ...         integrated LUFS (BS.1770) and peak dBFS
    python tools/listen.py chords IN.wav BEAT_MS [OFFSET_MS]

Compiles and runs synth.c, mix.c, fx.c, tools/host/mix_ref.c, and
tools/host/listen.c natively with -DGEO_HOST so every bit matches Dioptase.
"""
import math
import os
import subprocess
import sys
import wave

for _name in ("OPENBLAS_NUM_THREADS", "OMP_NUM_THREADS", "MKL_NUM_THREADS"):
    os.environ.setdefault(_name, "1")

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
LISTEN = os.path.join(ROOT, "build", "host", "listen")
RATE = 25000

SOURCES = [
    "fx.c", "mix.c", "synth.c",
    "tools/host/mix_ref.c", "tools/host/listen.c",
]
HEADERS = ["fx.h", "plat.h", "mix.h", "score.h", "audio.h", "synth.h"]

PIECE_NAMES = {
    1: "title", 2: "island", 3: "underwood", 4: "still_sea", 5: "drift",
    6: "works", 7: "hush", 8: "rind", 9: "ember", 10: "nursery", 11: "obsidian",
    12: "great_underwood", 13: "great_still_sea", 14: "great_drift",
    15: "great_works", 16: "great_hush", 17: "meeting",
    18: "end_one", 19: "end_all",
}

PIECE_ROOMS = {
    1: 1, 2: 0, 3: 1, 4: 2, 5: 3, 6: 4, 7: 5, 8: 6,
    9: 1, 10: 7, 11: 6,
    12: 1, 13: 2, 14: 3, 15: 4, 16: 5, 17: 6, 18: 0, 19: 0,
}

# Layer progression orders for showcasing each piece's light-driven bloom.
PIECE_GROWING = {
    1: (64, ["28:layers:3"]),
    2: (100, ["10:layers:3", "20:layers:7", "30:layers:15", "40:layers:31",
              "50:layers:63", "60:layers:127", "70:layers:255", "82:layers:511"]),
    3: (96, ["16:layers:3", "32:layers:7", "48:layers:15", "64:layers:31", "80:layers:63"]),
    4: (96, ["16:layers:3", "32:layers:7", "48:layers:15", "64:layers:31", "80:layers:63"]),
    5: (96, ["16:layers:3", "32:layers:7", "48:layers:15", "64:layers:31", "80:layers:63"]),
    6: (96, ["16:layers:3", "32:layers:7", "48:layers:15", "64:layers:31", "80:layers:63"]),
    7: (72, ["12:layers:3", "15:effect:61:220", "22:effect:62:220", "24:layers:7",
             "29:effect:63:220", "36:layers:15", "38:effect:64:220", "45:effect:65:220",
             "48:layers:31", "52:effect:66:220", "58:effect:67:220", "60:layers:63", "64:effect:68:220"]),
    8: (90, ["15:layers:3", "30:layers:7", "45:layers:15", "60:layers:31", "75:layers:63"]),
    9: (60, ["20:layers:3", "40:layers:7"]),
    10: (60, ["20:layers:3", "40:layers:7"]),
    11: (60, ["20:layers:3", "40:layers:7"]),
    12: (60, ["30:layers:3"]),
    13: (60, ["30:layers:3"]),
    14: (60, ["30:layers:3"]),
    15: (60, ["30:layers:3"]),
    16: (60, ["30:layers:3"]),
    17: (60, ["28:layers:3"]),
    18: (64, []),
    19: (94, []),
}

SFX_NAMES = [
    (1, "dig_soft"), (2, "dig_wood"), (3, "dig_stone"), (4, "dig_old_stone"),
    (5, "dig_crystal"), (6, "dig_metal"), (7, "dig_sand"), (8, "dig_snow"),
    (9, "break_soft"), (10, "break_wood"), (11, "break_stone"), (12, "break_old_stone"),
    (13, "break_crystal"), (14, "break_metal"), (15, "break_sand"), (16, "break_snow"),
    (17, "place_soft"), (18, "place_wood"), (19, "place_stone"), (20, "place_old_stone"),
    (21, "place_crystal"), (22, "place_metal"), (23, "place_sand"), (24, "place_snow"),
    (25, "step_grass"), (26, "step_soil"), (27, "step_stone"), (28, "step_wood"),
    (29, "step_metal"), (30, "step_sand"), (31, "step_snow"), (32, "step_leaves"),
    (33, "step_water"), (34, "jump"), (35, "land"), (36, "swim"), (37, "dive_in"), (38, "surface"),
    (39, "lamp_on"), (40, "lamp_fade"), (41, "root_grow"), (42, "root_retract"),
    (43, "dimling_chirp"), (44, "dimling_suck"), (45, "dimling_pop"),
    (46, "gnawer_far"), (47, "gnawer_near"), (48, "gnawer_break"), (49, "still_move"),
    (50, "moth_wing"), (51, "moth_call"), (52, "moth_dust"),
    (53, "eel_glide"), (54, "eel_zap"), (55, "whale_call"), (56, "whale_breach"),
    (57, "clerk_step"), (58, "clerk_chirp"), (59, "listener_turn"), (60, "listener_echo"),
    (61, "bell_0_A4"), (62, "bell_1_Cs5"), (63, "bell_2_Fs5"), (64, "bell_3_E5"),
    (65, "bell_4_B4"), (66, "bell_5_Fs3"), (67, "bell_6_Fs4"), (68, "bell_7_D3"),
    (69, "brittle_sing_0"), (70, "brittle_sing_1"), (71, "brittle_sing_2"), (72, "brittle_sing_3"),
    (73, "brittle_break"),
    (74, "gate_open"), (75, "gate_close"), (76, "switch"), (77, "plate_down"), (78, "plate_up"),
    (79, "mover"), (80, "drill"), (81, "wheel_turn"), (82, "wire_pulse"), (83, "spark"),
    (84, "ember_hiss"), (85, "steam"), (86, "fire_ignite"), (87, "ice_melt"), (88, "ice_crack"), (89, "blast"),
    (90, "menu_move"), (91, "menu_pick"), (92, "menu_back"), (93, "menu_open"),
    (94, "clap"), (95, "choir_fail"),
    (96, "travel"), (97, "time_turn"),
    (98, "drop_0"), (99, "drop_1"), (100, "drop_2"), (101, "drop_3"),
    (102, "drop_rise"), (103, "call_out"), (104, "call_land"), (105, "sun_ask"),
    (106, "lamp_step_back"), (107, "lamp_rush"),
    (108, "listener_heart"), (109, "listener_close"), (110, "listener_glance"), (111, "panes_fall"),
    (112, "hand_grip"), (113, "hand_release"), (114, "hand_wind_down"),
    (115, "body_free"), (116, "float_0"), (117, "float_1"), (118, "float_2"), (119, "float_3"),
    (120, "float_carries"),
]

MOMENT_LIST = [
    (1, "lamp_underwood", 1, 2.2),
    (1, "lamp_still_sea", 2, 2.2),
    (1, "lamp_drift", 3, 2.2),
    (4, "shard_start", 1, 4.0),
    (5, "shard_end", 1, 3.5),
    (6, "mote", 1, 2.5),
    (7, "found", 1, 3.5),
    (8, "pick", 1, 3.5),
    (9, "hurt", 1, 2.0),
    (10, "lamp_out", 1, 3.5),
    (2, "sun_wakes", 1, 14.0),
    (3, "heart_wakes", 1, 27.0),
]


def build():
    """Compile build/host/listen if older than any source or header."""
    os.makedirs(os.path.dirname(LISTEN), exist_ok=True)
    newest = max(os.path.getmtime(os.path.join(ROOT, s)) for s in SOURCES + HEADERS)
    if os.path.exists(LISTEN) and os.path.getmtime(LISTEN) > newest:
        return
    cmd = [
        "gcc", "-O2", "-g", "-DGEO_HOST", "-fwrapv", "-fno-strict-aliasing",
        "-Wall", "-Wextra", "-o", LISTEN,
    ] + SOURCES
    subprocess.run(cmd, cwd=ROOT, check=True)


def render(out, seconds, orders):
    """Run build/host/listen to render orders for `seconds` into `out`."""
    build()
    subprocess.run([LISTEN, "-q", out, "%g" % seconds] + orders, cwd=ROOT, check=True)


def read_wav(path):
    """Read mono 16-bit WAV samples normalized to -1..1."""
    with wave.open(path) as w:
        return np.frombuffer(w.readframes(w.getnframes()), np.int16).astype(np.float64) / 32768.0


def biquad(x, b, a):
    """Apply a direct-form second-order IIR filter."""
    y = np.zeros_like(x)
    x1 = x2 = y1 = y2 = 0.0
    b0, b1, b2 = b
    _, a1, a2 = a
    for i in range(len(x)):
        v = b0 * x[i] + b1 * x1 + b2 * x2 - a1 * y1 - a2 * y2
        x2, x1, y2, y1 = x1, x[i], y1, v
        y[i] = v
    return y


def lfilter(b, a, x):
    """Filter x using scipy if available, falling back to pure numpy/python."""
    try:
        import scipy.signal
        return scipy.signal.lfilter(b, a, x)
    except ImportError:
        return biquad(x, b, a)


def k_weight(x, rate=RATE):
    """ITU-R BS.1770 K-weighting pre-filter at `rate` Hz."""
    f0, g, q = 1681.974450955533, 3.999843853973347, 0.7071752369554196
    k = math.tan(math.pi * f0 / rate)
    vh = 10 ** (g / 20)
    vb = vh ** 0.4996667741545416
    a0 = 1 + k / q + k * k
    b = ((vh + vb * k / q + k * k) / a0, 2 * (k * k - vh) / a0, (vh - vb * k / q + k * k) / a0)
    a = (1.0, 2 * (k * k - 1) / a0, (1 - k / q + k * k) / a0)
    y = lfilter(b, a, x)
    f0, q = 38.13547087602444, 0.5003270373238773
    k = math.tan(math.pi * f0 / rate)
    a0 = 1 + k / q + k * k
    b = (1.0, -2.0, 1.0)
    a = (1.0, 2 * (k * k - 1) / a0, (1 - k / q + k * k) / a0)
    return lfilter(b, a, y)


def loudness(x, rate=RATE):
    """Compute integrated LUFS (BS.1770-4 gated) and peak dBFS."""
    y = k_weight(x, rate)
    block, step = int(0.4 * rate), int(0.1 * rate)
    if len(y) < block:
        p = np.mean(y ** 2) + 1e-20
        return -0.691 + 10 * math.log10(p), 20 * math.log10(np.max(np.abs(x)) + 1e-9)
    powers = np.array([np.mean(y[i:i + block] ** 2) for i in range(0, len(y) - block + 1, step)])
    lk = -0.691 + 10 * np.log10(powers + 1e-20)
    gated = powers[lk > -70]
    if not len(gated):
        return -99.0, 20 * math.log10(np.max(np.abs(x)) + 1e-9)
    rel = -0.691 + 10 * math.log10(np.mean(gated)) - 10
    final = gated[(-0.691 + 10 * np.log10(gated)) > rel]
    if not len(final):
        final = gated
    return -0.691 + 10 * math.log10(np.mean(final)), 20 * math.log10(np.max(np.abs(x)) + 1e-9)


def picture(src, out, a=0.0, b=None, top=6000):
    """Write a mel-scaled spectrogram PNG of src[a:b]."""
    from PIL import Image
    x = read_wav(src)
    x = x[int(a * RATE):int(b * RATE) if b else None]
    n, hop = 2048, 125
    win = np.hanning(n)
    frames = [np.abs(np.fft.rfft(x[i:i + n] * win)) for i in range(0, max(len(x) - n, 1), hop)]
    s = 20 * np.log10(np.array(frames).T + 1e-9)
    s -= s.max()
    freqs = np.fft.rfftfreq(n, 1 / RATE)
    rows = 400
    mel = lambda f: 2595 * np.log10(1 + f / 700)
    wanted = 700 * (10 ** (np.linspace(mel(40), mel(top), rows) / 2595) - 1)
    idx = np.searchsorted(freqs, wanted).clip(0, len(freqs) - 1)
    img = s[idx][::-1]
    img = np.clip((img + 70) / 70 * 255, 0, 255).astype(np.uint8)
    Image.fromarray(img).resize((min(img.shape[1], 2400), rows)).save(out)


PCS = ["C", "Db", "D", "Eb", "E", "F", "Gb", "G", "Ab", "A", "Bb", "B"]


def chords(src, beat_ms, offset_ms=0.0):
    """Extract the top three pitch classes per beat from a WAV file."""
    x = read_wav(src)
    n = 8192
    beat = int(beat_ms * RATE / 1000)
    t = int(offset_ms * RATE / 1000)
    out = []
    freqs = np.fft.rfftfreq(n, 1 / RATE)
    keep = (freqs > 60) & (freqs < 2500)
    pcs = (np.round(12 * np.log2(freqs[keep] / 440.0)) + 69).astype(int) % 12
    while t + beat <= len(x):
        seg = x[t:t + beat]
        spec = np.abs(np.fft.rfft(seg * np.hanning(len(seg)), n))[keep] ** 2
        chroma = np.bincount(pcs, spec, 12)
        top = np.argsort(chroma)[::-1][:3]
        out.append(" ".join(PCS[i] for i in sorted(top, key=lambda i: -chroma[i])))
        t += beat
    return out


def render_moments(out_wav, list_path=None):
    """Render all 10 musical moments sequentially with clean gaps."""
    orders = ["0:ambience:0", "0:room:1"]
    lines = []
    t = 0.5
    for mom_id, label, world, gap in MOMENT_LIST:
        orders.append("%g:moment:%d:%d" % (t, mom_id, world))
        lines.append("%6.2fs  moment %2d  world %d  %s" % (t, mom_id, world, label))
        t += gap
    render(out_wav, t + 1.5, orders)
    if list_path:
        with open(list_path, "w") as f:
            f.write("\n".join(lines) + "\n")


def render_effects(out_wav, list_path=None, subset=None):
    """Render effects sequentially with timestamp index."""
    orders = ["0:ambience:0", "0:room:1"]
    lines = []
    t = 0.4
    items = SFX_NAMES if subset is None else [x for x in SFX_NAMES if x[0] in subset]
    for sfx_id, name in items:
        if sfx_id == 61:
            orders.append("%g:room:5" % (t - 0.1))  # hear the 8 bells in The Hush.
        elif sfx_id == 74:
            orders.append("%g:room:4" % (t - 0.1))  # mechanisms in machine hall
        elif sfx_id == 84:
            orders.append("%g:room:1" % (t - 0.1))
        orders.append("%g:effect:%d:240" % (t, sfx_id))
        lines.append("%6.2fs  sfx %2d  %s" % (t, sfx_id, name))
        if sfx_id in (55, 56):
            t += 3.2
        elif 61 <= sfx_id <= 68:
            t += 1.6
        elif sfx_id in (51, 89):
            t += 2.0
        else:
            t += 1.15
    render(out_wav, t + 2.0, orders)
    if list_path:
        with open(list_path, "w") as f:
            f.write("\n".join(lines) + "\n")


def main():
    """CLI entrypoint for building, rendering, and analyzing GEODE 2 audio."""
    a = sys.argv[1:]
    if not a:
        sys.exit(__doc__)
    cmd = a[0]
    if cmd == "build":
        build()
    elif cmd == "piece":
        n, sec, out = int(a[1]), float(a[2]), a[3]
        orders = ["0:room:%d" % (int(a[5]) if len(a) > 5 else PIECE_ROOMS.get(n, 1)), "0:music:%d" % n]
        if len(a) > 4:
            orders.append("0:layers:%d" % int(a[4], 0))
        render(out, sec, orders)
    elif cmd == "moments":
        render_moments(a[1], a[2] if len(a) > 2 else None)
    elif cmd == "effects":
        render_effects(a[1], a[2] if len(a) > 2 else None)
    elif cmd == "round1":
        out_dir = a[1]
        os.makedirs(out_dir, exist_ok=True)
        for n in (1, 3):
            sec, grow = PIECE_GROWING[n]
            render(os.path.join(out_dir, "%02d_%s.wav" % (n, PIECE_NAMES[n])), sec,
                   ["0:room:%d" % PIECE_ROOMS[n], "0:music:%d" % n] + grow)
        render_moments(os.path.join(out_dir, "moments.wav"), os.path.join(out_dir, "moments.txt"))
        r1_sfx = set(range(1, 36)) | {39, 40, 41, 42, 43, 44, 45}
        render_effects(os.path.join(out_dir, "round1_effects.wav"), os.path.join(out_dir, "round1_effects.txt"), r1_sfx)
    elif cmd == "all":
        out_dir = a[1]
        os.makedirs(out_dir, exist_ok=True)
        for n, name in sorted(PIECE_NAMES.items()):
            sec, grow = PIECE_GROWING[n]
            render(os.path.join(out_dir, "%02d_%s.wav" % (n, name)), sec,
                   ["0:room:%d" % PIECE_ROOMS[n], "0:music:%d" % n] + grow)
        render_moments(os.path.join(out_dir, "moments.wav"), os.path.join(out_dir, "moments.txt"))
        render_effects(os.path.join(out_dir, "effects.wav"), os.path.join(out_dir, "effects.txt"))
        # Render a dedicated hums & rooms showcase as well.
        hum_orders = ["0:ambience:0", "0:room:1"]
        t = 0.5
        for h in range(8):
            hum_orders.append("%g:hum:%d:220" % (t, h))
            hum_orders.append("%g:hum:%d:0" % (t + 2.8, h))
            t += 3.5
        render(os.path.join(out_dir, "hums.wav"), t + 1.0, hum_orders)
    elif cmd == "picture":
        picture(a[1], a[2], float(a[3]) if len(a) > 3 else 0.0, float(a[4]) if len(a) > 4 else None)
    elif cmd == "loudness":
        for path in a[1:]:
            lufs, peak = loudness(read_wav(path))
            print("%-42s %6.1f LUFS  peak %5.1f dBFS" % (os.path.basename(path), lufs, peak))
    elif cmd == "chords":
        for i, c in enumerate(chords(a[1], float(a[2]), float(a[3]) if len(a) > 3 else 0.0)):
            print("%3d.%d %s" % (i // 4 + 1, i % 4 + 1, c))
    else:
        sys.exit(__doc__)


if __name__ == "__main__":
    main()
