"""Offline renderer and acoustic analyzer for DELVE 2 sound.

    python tools/listen.py build                       compile build/host/listen
    python tools/listen.py piece N SEC OUT.wav [MASK [ROOM]]
    python tools/listen.py showcase DIR                render strokes, signs, slow, calls, lullaby
    python tools/listen.py moments OUT.wav [LIST.txt]  all 16 musical moments
    python tools/listen.py effects OUT.wav [LIST.txt]  all 136 effects with timestamps
    python tools/listen.py all DIR                     render all pieces, showcases, moments, effects, hums, rooms
    python tools/listen.py picture IN.wav OUT.png [FROM TO]
    python tools/listen.py loudness IN.wav ...         integrated LUFS (BS.1770) and peak dBFS
    python tools/listen.py clashes                     check every pair of layers in every piece for minor-second clashes

Compiles and runs synth.c, mix.c, tools/host/mix_ref.c, and tools/host/listen.c
natively with -DDELVE_HOST so every bit matches Dioptase.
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
    "mix.c", "synth.c",
    "tools/host/mix_ref.c", "tools/host/listen.c",
]
HEADERS = ["mix.h", "score.h", "audio.h", "synth.h"]

PIECE_NAMES = {
    1: "title", 2: "home", 3: "workings", 4: "halls", 5: "sea", 6: "wood",
    7: "house", 8: "small", 9: "boss_dog", 10: "boss_precentor",
    11: "boss_fish", 12: "boss_sun", 13: "boss_mother",
    14: "end_game", 15: "end_ascent", 16: "credits",
}

PIECE_ROOMS = {
    1: 1, 2: 0, 3: 2, 4: 5, 5: 6, 6: 7, 7: 8, 8: 9,
    9: 2, 10: 5, 11: 6, 12: 7, 13: 8, 14: 9, 15: 3, 16: 4,
}

# Showcase schedules so each WAV demonstrates the piece's layers blooming over time.
PIECE_GROWING = {
    1: (66, ["32:layers:3"]),
    2: (62, ["30:layers:3"]),
    3: (92, ["22:layers:3", "46:layers:7", "68:layers:11"]),
    4: (92, ["22:layers:3", "46:layers:7", "68:layers:15"]),
    5: (92, ["22:layers:3", "46:layers:7", "68:layers:15"]),
    6: (100, ["18:layers:3", "36:layers:7", "54:layers:15", "72:layers:19"]),
    7: (88, ["22:layers:3", "44:layers:7", "66:layers:15"]),
    8: (64, ["32:layers:3"]),
    9: (68, ["22:layers:3", "44:layers:7"]),
    10: (68, ["22:layers:3", "44:layers:7"]),
    11: (68, ["22:layers:3", "44:layers:7"]),
    12: (68, ["22:layers:3", "44:layers:7"]),
    13: (68, ["22:layers:3", "44:layers:7"]),
    14: (56, ["11:layers:2", "22:layers:4", "33:layers:8", "44:layers:16"]),
    15: (122, []),
    16: (182, []),
}

MOMENT_LIST = [
    (1, "crystal_0", 0, 2.0), (2, "crystal_1", 0, 2.0), (3, "crystal_2", 0, 2.0),
    (4, "crystal_3", 0, 2.0), (5, "crystal_4_grow", 0, 3.2),
    (6, "flame_of_life", 0, 3.8), (7, "second_ring", 0, 4.8),
    (8, "hurt", 0, 1.8), (9, "die", 0, 3.2),
    (10, "break_sign", 0, 3.2),
    (11, "great_flash", 0, 3.6), (11, "great_steam", 3, 3.6), (11, "great_quake", 5, 3.6),
    (12, "door_first", 0, 4.2), (13, "secret", 0, 3.4),
    (14, "bed", 0, 3.4), (15, "kind", 0, 2.8), (16, "scene_before", 0, 4.2),
]

SFX_NAMES = [
    (1, "step_stone"), (2, "step_wood"), (3, "step_gravel"), (4, "step_metal"),
    (5, "step_water"), (6, "step_carpet"), (7, "step_dust"),
    (8, "jump"), (9, "land"), (10, "dash"), (11, "climb"),
    (12, "spark"), (13, "spark_stone"), (14, "spark_body"), (15, "sign_dust"),
    (16, "sign_send"), (17, "sign_self"), (18, "sign_set"),
    (19, "light_on"), (20, "dark_out"), (21, "push_hit"), (22, "pull_drag"),
    (23, "open_lock"), (24, "close_bind"), (25, "fire_catch"), (26, "cold_freeze"),
    (27, "ice_shatter"), (28, "rise_pillar"), (29, "fall_shock"),
    (30, "wake_ring"), (31, "sleep_hush"), (32, "after_grow"), (33, "before_mend"),
    (34, "great_flash"), (35, "great_shatter"), (36, "great_bite"), (37, "great_steam"),
    (38, "great_dream"), (39, "great_quake"), (40, "great_stop"),
    (41, "door_wood_open"), (42, "door_wood_close"), (43, "door_iron_open"), (44, "door_iron_close"),
    (45, "door_stone_open"), (46, "door_stone_close"), (47, "door_great_open"), (48, "door_great_close"),
    (49, "lid_shut"), (50, "barrel"), (51, "cart"), (52, "wheel_roll"),
    (53, "chain"), (54, "bell"), (55, "glass"), (56, "bowl"),
    (57, "lift_start"), (58, "lift_stop"), (59, "lamplighter_pole"),
    (60, "dog_claw"), (61, "dog_bark"), (62, "dog_crouch"), (63, "dog_bite"),
    (64, "dog_whine"), (65, "dog_end"), (66, "gooddog_howl"),
    (67, "bigdog_step"), (68, "bigdog_bark"), (69, "bigdog_pounce"), (70, "bigdog_hurt"), (71, "bigdog_end"),
    (72, "bird_flap"), (73, "bird_clap"), (74, "bird_dive"), (75, "bird_hurt"), (76, "bird_fold"),
    (77, "moon_hum"), (78, "moon_beam"), (79, "moon_slide"), (80, "moon_hurt"), (81, "moon_break"),
    (82, "fish_swim"), (83, "fish_teeth"), (84, "fish_bite"), (85, "fish_hurt"), (86, "fish_end"),
    (87, "bigfish_rise"), (88, "bigfish_open"), (89, "bigfish_bite"), (90, "bigfish_hurt"),
    (91, "soldier_march"), (92, "soldier_raise"), (93, "soldier_strike"), (94, "soldier_hurt"),
    (95, "soldier_salute"), (96, "verger_sweep"),
    (97, "horse_rock"), (98, "horse_windup"), (99, "horse_charge"), (100, "horse_hurt"), (101, "horse_end"),
    (102, "tree_sway"), (103, "tree_knuckle"), (104, "tree_grab"), (105, "tree_hurt"), (106, "tree_wave"),
    (107, "guest_saucer"), (108, "guest_scrape"), (109, "guest_reach"),
    (110, "porridge_blub"), (111, "porridge_swell"), (112, "porridge_splash"), (113, "porridge_crust"),
    (114, "gown_cloth"), (115, "gown_open"), (116, "gown_grab"), (117, "gown_hum"), (118, "gown_fall"),
    (119, "order_drift"), (120, "order_mute"), (121, "order_hurt"), (122, "order_fall"), (123, "precentor_slate"),
    (124, "sun_open"), (125, "sun_spikes"), (126, "sun_roll"), (127, "sun_hurt"), (128, "sun_set"),
    (129, "mother_step"), (130, "mother_cloth"), (131, "mother_reach"), (132, "mother_hum"), (133, "mother_kneel"),
    (134, "menu_move"), (135, "menu_pick"), (136, "menu_back"),
]


def build():
    """Compile build/host/listen if older than any source or header."""
    os.makedirs(os.path.dirname(LISTEN), exist_ok=True)
    newest = max(os.path.getmtime(os.path.join(ROOT, s)) for s in SOURCES + HEADERS)
    if os.path.exists(LISTEN) and os.path.getmtime(LISTEN) > newest:
        return
    cmd = [
        "gcc", "-O2", "-g", "-DDELVE_HOST", "-fwrapv", "-fno-strict-aliasing",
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
    """Filter x using scipy if available, falling back to pure python."""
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
    lk = -0.691 + 10.0 * np.log10(powers + 1e-20)
    gated = powers[lk > -70]
    if not len(gated):
        return -99.0, 20 * math.log10(np.max(np.abs(x)) + 1e-9)
    rel = -0.691 + 10.0 * math.log10(np.mean(gated)) - 10.0
    final = gated[(-0.691 + 10.0 * np.log10(gated)) > rel]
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


def render_showcase(out_dir):
    """Render strokes, signs, slow-time demo, deep calls, and the lullaby in 3 settings."""
    os.makedirs(out_dir, exist_ok=True)

    # 1. Strokes & signs across all four voices (Staff, Order, Great, Deep) + slow-time demo.
    orders = ["0:ambience:0", "0:room:4", "0:music:3", "0:layers:3"]  # Workings (D minor)
    t = 0.8
    # First hear the Workings music briefly, then pull into slow-time while writing WAKE (D R U)!
    orders.append("3.0:slow:255")
    orders.append("3.3:stroke:0:0")  # Staff D (1)
    orders.append("3.7:stroke:0:2")  # Staff R (5)
    orders.append("4.1:stroke:0:3")  # Staff U (8)
    orders.append("4.6:slow:0")
    orders.append("4.7:sign:0:8")    # Staff speaks WAKE!
    # Order choirboy writes OPEN (U R D), player answers CLOSE (U L D) and breaks it!
    orders.append("7.0:room:5")
    orders.append("7.2:music:4")     # Halls (E minor)
    orders.append("8.5:stroke:1:3")  # Order U (8)
    orders.append("9.0:stroke:1:2")  # Order R (5)
    orders.append("9.5:stroke:1:0")  # Order D (1)
    orders.append("10.2:slow:255")
    orders.append("10.4:stroke:0:3") # Staff U (8)
    orders.append("10.75:stroke:0:1")# Staff L (3)
    orders.append("11.1:stroke:0:0") # Staff D (1)
    orders.append("11.45:slow:0")
    orders.append("11.5:sign:0:5")   # Staff speaks CLOSE
    orders.append("11.75:moment:10:0") # MOMENT_BREAK_SIGN!
    # Great creature organ pipe writes FIRE (U R U), then Deep writes SLEEP (D L U).
    orders.append("15.0:stroke:2:3")
    orders.append("15.6:stroke:2:2")
    orders.append("16.2:stroke:2:3")
    orders.append("17.0:sign:2:6")
    orders.append("20.0:music:8")    # Small Place (C major)
    orders.append("20.5:room:9")
    orders.append("21.2:stroke:3:0")
    orders.append("22.0:stroke:3:1")
    orders.append("22.8:stroke:3:3")
    orders.append("23.8:sign:3:9")
    render(os.path.join(out_dir, "00_strokes_signs_slow.wav"), 27.0, orders)

    # 2. All voices of the deep (calls) + all 8 pairs of signs in C major.
    c_orders = ["0:ambience:0", "0:room:5", "0:music:8", "0:layers:0"]
    c_orders.extend([
        "0.5:call:0:220",   # CALL_HELLO
        "4.2:call:1:220",   # CALL_HELLO_ANSWER
        "8.2:room:9",
        "8.5:call:2:220",   # CALL_WAKE_BED (most tender sound in the game)
        "12.5:call:3:220",  # CALL_SLEEP_SAME
        "16.5:room:3",
        "16.8:call:4:220",  # CALL_GOODBYE_FAR
    ])
    # Follow with the complete lullaby spoken sign by sign on the staff (LIGHT..GOODBYE).
    t = 21.0
    for sig in (0, 1, 4, 5, 8, 9, 14, 15):
        c_orders.append("%g:sign:0:%d" % (t, sig))
        t += 1.6
    render(os.path.join(out_dir, "00_calls_and_sign_lullaby.wav"), t + 2.0, c_orders)


def render_moments(out_wav, list_path=None):
    """Render all 16 musical moments sequentially in Workings (D minor) and Small Place (C major)."""
    orders = ["0:ambience:0", "0:room:2", "0:music:3", "0:layers:0"]
    lines = []
    t = 0.5
    for mom_id, label, arg, gap in MOMENT_LIST:
        if mom_id == 14:
            orders.append("%g:music:8" % (t - 0.1))
            orders.append("%g:layers:0" % (t - 0.08))
            orders.append("%g:room:9" % (t - 0.05))
        orders.append("%g:moment:%d:%d" % (t, mom_id, arg))
        lines.append("%6.2fs  moment %2d  arg %d  %s" % (t, mom_id, arg, label))
        t += gap
    render(out_wav, t + 1.5, orders)
    if list_path:
        with open(list_path, "w") as f:
            f.write("\n".join(lines) + "\n")


def render_effects(out_wav, list_path=None):
    """Render all 136 sound effects sequentially with timestamp index."""
    orders = ["0:ambience:0", "0:room:2"]
    lines = []
    t = 0.4
    for sfx_id, name in SFX_NAMES:
        if sfx_id == 45:
            orders.append("%g:room:4" % (t - 0.08))
        elif sfx_id == 82:
            orders.append("%g:room:6" % (t - 0.08))
        elif sfx_id == 102:
            orders.append("%g:room:7" % (t - 0.08))
        elif sfx_id == 107:
            orders.append("%g:room:8" % (t - 0.08))
        orders.append("%g:effect:%d:235" % (t, sfx_id))
        lines.append("%6.2fs  sfx %3d  %s" % (t, sfx_id, name))
        if sfx_id in (37, 39, 47, 48, 77, 87, 88, 124, 128, 131, 132):
            t += 2.2
        elif sfx_id in (28, 32, 33, 38, 54, 66, 98, 103, 115, 117):
            t += 1.6
        else:
            t += 1.05
    render(out_wav, t + 1.8, orders)
    if list_path:
        with open(list_path, "w") as f:
            f.write("\n".join(lines) + "\n")


def render_hums_and_rooms(out_dir):
    """Render all 10 continuous hums and all 10 room acoustics."""
    os.makedirs(out_dir, exist_ok=True)
    hum_orders = ["0:ambience:0", "0:room:2", "0:music:3", "0:layers:0"]
    t = 0.4
    for h in range(10):
        hum_orders.append("%g:hum:%d:220" % (t, h))
        hum_orders.append("%g:hum:%d:0" % (t + 3.0, h))
        t += 3.8
    render(os.path.join(out_dir, "hums.wav"), t + 1.0, hum_orders)

    # All 10 rooms: steady bed + one staff stroke + one step so each echo tail is audible.
    room_orders = ["0:ambience:3", "0:music:8", "0:layers:0"]
    t = 0.2
    for r in range(10):
        room_orders.append("%g:room:%d" % (t, r))
        room_orders.append("%g:stroke:0:3" % (t + 0.6))
        room_orders.append("%g:effect:1:210" % (t + 1.4))
        t += 5.5
    render(os.path.join(out_dir, "rooms.wav"), t + 1.5, room_orders)


def check_clashes():
    """Inspect every pair of simultaneous layers in every piece for minor-second (1 semitone) clashes."""
    sys.path.insert(0, HERE)
    import gen_music
    pieces, _ = gen_music.collect()
    total_clashes = 0
    for pid, p in sorted(pieces.items()):
        if len(p.tracks) < 2:
            continue
        # Ignore Wood layer 2 (night minor shadow) vs layer 4 (sun major) since they are mutually exclusive states.
        pair_clashes = []
        for a in range(len(p.tracks)):
            for b in range(a + 1, len(p.tracks)):
                if pid == 6 and {a, b} == {2, 4}:
                    continue
                if pid == 14:
                    continue  # end_game layers are sequential waiting stages, one active at a time
                ta = p.tracks[a].notes
                tb = p.tracks[b].notes
                hits = 0
                for na in ta:
                    if na[2] == 14:  # skip unpitched/percussive ticks
                        continue
                    sa, ea, pa = na[0], na[0] + na[1], na[3] % 12
                    for nb in tb:
                        if nb[2] == 14:
                            continue
                        sb, eb = nb[0], nb[0] + nb[1]
                        if sb >= ea or sa >= eb:
                            continue
                        pb = nb[3] % 12
                        diff = abs(pa - pb)
                        if diff in (1, 11) and abs(na[3] - nb[3]) <= 13:
                            hits += 1
                if hits:
                    pair_clashes.append((a, b, hits))
                    total_clashes += hits
        status = "OK" if not pair_clashes else "CLASHES: " + ", ".join("L%d-L%d:%d" % x for x in pair_clashes)
        print("%-20s %s" % (PIECE_NAMES.get(pid, str(pid)), status))
    return total_clashes


def main():
    """CLI entrypoint for building, rendering, and analyzing DELVE 2 audio."""
    a = sys.argv[1:]
    if not a:
        sys.exit(__doc__)
    cmd = a[0]
    if cmd == "build":
        build()
    elif cmd == "piece":
        n, sec, out = int(a[1]), float(a[2]), a[3]
        orders = ["0:room:%d" % (int(a[5]) if len(a) > 5 else PIECE_ROOMS.get(n, 2)), "0:music:%d" % n]
        if len(a) > 4:
            orders.append("0:layers:%d" % int(a[4], 0))
        render(out, sec, orders)
    elif cmd == "showcase":
        render_showcase(a[1])
    elif cmd == "moments":
        render_moments(a[1], a[2] if len(a) > 2 else None)
    elif cmd == "effects":
        render_effects(a[1], a[2] if len(a) > 2 else None)
    elif cmd == "clashes":
        n = check_clashes()
        print("Total cross-layer minor-second clashes: %d" % n)
    elif cmd == "all":
        out_dir = a[1]
        os.makedirs(out_dir, exist_ok=True)
        render_showcase(out_dir)
        for n, name in sorted(PIECE_NAMES.items()):
            sec, grow = PIECE_GROWING[n]
            render(os.path.join(out_dir, "%02d_%s.wav" % (n, name)), sec,
                   ["0:room:%d" % PIECE_ROOMS[n], "0:music:%d" % n] + grow)
        render_moments(os.path.join(out_dir, "moments.wav"), os.path.join(out_dir, "moments.txt"))
        render_effects(os.path.join(out_dir, "effects.wav"), os.path.join(out_dir, "effects.txt"))
        render_hums_and_rooms(out_dir)
    elif cmd == "picture":
        picture(a[1], a[2], float(a[3]) if len(a) > 3 else 0.0, float(a[4]) if len(a) > 4 else None)
    elif cmd == "loudness":
        for path in a[1:]:
            lufs, peak = loudness(read_wav(path))
            print("%-42s %6.1f LUFS  peak %5.1f dBFS" % (os.path.basename(path), lufs, peak))
    else:
        sys.exit(__doc__)


if __name__ == "__main__":
    main()
