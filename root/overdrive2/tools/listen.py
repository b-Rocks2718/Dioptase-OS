"""Offline renderer, acoustic analyzer, and listening harness for OVERDRIVE 2 sound.

    python tools/listen.py build                         compile build/host/listen
    python tools/listen.py engines DIR                   render 3 engine models (2 min each)
    python tools/listen.py road DIR                      render road surfaces, wind, drift, scrape, pass, others
    python tools/listen.py radio DIR                     render radio tuning, tunnel, stall, Lou & voices, pacenotes
    python tools/listen.py effects OUT.wav [LIST.txt]    render all 58 sound effects
    python tools/listen.py piece N SEC OUT.wav [MASK]    render a music piece
    python tools/listen.py hear LOG.txt OUT.wav [MUSIC [LAYERS]]
                                                         render play -hear log into WAV at 60 Hz picture timing
    python tools/listen.py play SCRIPT OUT.wav [MUSIC [LAYERS]]
                                                         run play -hear on SCRIPT and render WAV
    python tools/listen.py drive10 OUT.wav               render a 10-minute realistic driving session
    python tools/listen.py all DIR                       render full listening suite into DIR
    python tools/listen.py loudness IN.wav ...           integrated LUFS (BS.1770) and peak dBFS
    python tools/listen.py picture IN.wav OUT.png [A B]  mel spectrogram PNG
    python tools/listen.py clashes                       verify zero cross-layer minor-second clashes
"""
import math
import os
import subprocess
import sys
import tempfile
import wave

for _name in ("OPENBLAS_NUM_THREADS", "OMP_NUM_THREADS", "MKL_NUM_THREADS"):
    os.environ.setdefault(_name, "1")

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
LISTEN = os.path.join(ROOT, "build", "host", "listen")
WORK = os.path.join(ROOT, "build", "listen")
RATE = 25000

SOURCES = ["mix.c", "synth.c", "tools/host/listen.c"]
HEADERS = ["mix.h", "audio.h"]

PIECE_NAMES = {
    1: "coast_waltz",
    2: "corniche_synthwave",
    3: "port_bossa",
    4: "city_neon",
    5: "underpass",
    6: "steel_harbour",
    7: "flats_salt",
    8: "rain_glass",
    9: "pass_snow",
    10: "gallery_hairpins",
    11: "drowned_tide",
    12: "old_road",
    13: "old_ring",
    14: "sunrise_choir",
    15: "rival_odette",
    16: "rival_bram",
    17: "rival_ines",
    18: "rival_twins",
    19: "rival_veit",
    20: "rival_sal",
    21: "rival_seven",
    22: "title",
    23: "home",
    24: "credits",
    25: "gp_lamp",
    26: "gp_neon",
    27: "gp_snow",
    28: "gp_midnight",
    29: "gp_menu",
    30: "gp_results",
}

SFX_LIST = [
    (1, "starter", 2.4), (2, "exhaust_pop", 0.9), (3, "shunt", 1.0),
    (4, "shunt_hit", 1.1), (5, "hit", 1.2), (6, "hit_light", 0.9),
    (7, "lamp_break", 1.1), (8, "lamp_back", 1.1),
    (9, "drift_charge_1", 0.9), (10, "drift_charge_2", 0.9), (11, "drift_charge_3", 1.1),
    (12, "drift_boost", 1.1), (13, "overdrive_on", 1.4), (14, "overdrive_off", 1.1),
    (15, "brake_hard", 1.0), (16, "flash", 0.7), (17, "flash_answer", 1.3),
    (18, "station_bell", 1.8), (19, "station_wake", 1.7),
    (20, "blinker_ours", 0.7), (21, "blinker_theirs", 0.8), (22, "hazard_theirs", 0.9),
    (23, "wood_break", 1.0), (24, "mesh_give", 1.0),
    (25, "magnet_lock", 1.1), (26, "magnet_release", 1.0),
    (27, "water_splash", 1.3), (28, "jump", 1.0), (29, "land", 1.0),
    (30, "wing_open", 1.0), (31, "wing_fold", 0.9),
    (32, "horn_car", 1.1), (33, "horn_cabrio", 1.0), (34, "horn_patrol", 1.0),
    (35, "horn_haul", 1.6), (36, "horn_moto", 1.0), (37, "horn_rally", 1.0),
    (38, "horn_boat", 1.5), (39, "ship_horn", 3.2), (40, "thunder", 3.4),
    (41, "gull", 1.3), (42, "crane_clank", 1.2), (43, "bell_underwater", 2.4),
    (44, "avalanche_crack", 1.8), (45, "garage_door", 2.3),
    (46, "gravel_step", 0.8), (47, "seat_slide", 1.0), (48, "key_turn", 0.8),
    (49, "bonnet_pat", 0.8), (50, "map_open", 1.0), (51, "map_close", 0.9),
    (52, "cassette_in", 1.0), (53, "part_get", 1.4), (54, "postcard", 1.0),
    (55, "menu_move", 0.6), (56, "menu_pick", 0.9), (57, "menu_back", 0.9),
    (58, "duel_win", 2.2), (59, "cassette_found", 1.8), (60, "station_arrive", 2.1),
]


def build():
    """Compile build/host/listen if older than any source or header."""
    os.makedirs(os.path.dirname(LISTEN), exist_ok=True)
    newest = max(os.path.getmtime(os.path.join(ROOT, s)) for s in SOURCES + HEADERS)
    if os.path.exists(LISTEN) and os.path.getmtime(LISTEN) > newest:
        return
    cmd = [
        "gcc", "-O2", "-g", "-DOVERDRIVE_HOST", "-fwrapv", "-fno-strict-aliasing",
        "-Wall", "-Wextra", "-o", LISTEN,
    ] + SOURCES
    subprocess.run(cmd, cwd=ROOT, check=True)


def render(out, seconds, orders):
    """Run build/host/listen with a script file under WORK to render orders."""
    build()
    os.makedirs(WORK, exist_ok=True)
    os.makedirs(os.path.dirname(os.path.abspath(out)), exist_ok=True)
    script = os.path.join(WORK, "orders.txt")
    with open(script, "w") as f:
        for line in orders:
            f.write(line + "\n")
    subprocess.run([LISTEN, "-q", "-f", script, out, "%g" % seconds], cwd=ROOT, check=True)


def read_wav(path):
    """Read mono 16-bit WAV normalized to -1..1."""
    with wave.open(path) as w:
        return np.frombuffer(w.readframes(w.getnframes()), np.int16).astype(np.float64) / 32768.0


def biquad(x, b, a):
    """Direct-form second-order IIR filter."""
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


def engine_drive_script(model_id):
    """Build a 120-second realistic driving telemetry script for comparing engine models:
    starter -> rough idle -> 5-gear acceleration -> highway cruise -> lift-off & downshift ->
    hard drift bend -> overdrive sprint -> tunnel echo -> coasting -> stop & cooling ticks."""
    orders = ["0:engmodel:%d" % model_id, "0:room:5", "0:music:0"]
    # 0..4s: starter coughs twice and catches, garage idle
    orders.append("0.4:effect:1:230")
    orders.append("1.0:engine:0:0:40:1")
    orders.append("4.0:room:0")
    # 4..12s: rough idle with a brief blip
    orders.append("7.0:engine:0:0:180:1")
    orders.append("7.8:engine:0:0:20:1")
    # 12..32s: full 5-gear acceleration from 0 to 62 m/s
    t = 12.0
    spd = 0.0
    for step in range(200):
        t = 12.0 + step * 0.1
        spd = min(6200.0, spd + 35.0)
        gear = 1 if spd < 1600 else (2 if spd < 2800 else (3 if spd < 4200 else (4 if spd < 5600 else 5)))
        orders.append("%.2f:engine:%d:%d:240:1" % (t, int(spd), gear))
    # 32..52s: steady highway cruise (58..62 m/s), gentle throttle lifts
    for step in range(100):
        t = 32.0 + step * 0.2
        spd = 6000 + int(220 * math.sin(step * 0.12))
        thr = 165 if (step % 25) < 18 else 35
        orders.append("%.2f:engine:%d:5:%d:1" % (t, spd, thr))
    # 52..68s: brake into hairpin, downshift 5->4->3->2, drift corner with strain
    orders.append("52.0:engine:5200:4:20:33")
    orders.append("54.0:engine:3800:3:15:33")
    orders.append("56.0:engine:2600:2:180:5")   # ENG_RUNNING | ENG_DRIFT
    orders.append("59.5:engine:3100:2:240:5")
    orders.append("62.0:engine:3700:3:240:5")
    orders.append("64.5:engine:4400:3:250:1")
    orders.append("66.5:engine:5200:4:250:1")
    # 68..86s: OVERDRIVE surge up to 88 m/s (siren rises over engine!)
    for step in range(90):
        t = 68.0 + step * 0.2
        spd = min(8800, 5600 + step * 48)
        orders.append("%.2f:engine:%d:5:255:3" % (t, spd))  # ENG_RUNNING | ENG_OVERDRIVE
    # 86..100s: tunnel echo at speed, then exit to open air
    orders.append("86.0:room:2")
    orders.append("86.0:engine:7600:5:210:3")
    orders.append("92.0:engine:6400:5:180:1")
    orders.append("95.0:room:0")
    # 100..112s: lift-off overrun coasting down through gears
    orders.append("100.0:engine:5200:4:15:1")
    orders.append("103.5:engine:3600:3:10:1")
    orders.append("107.0:engine:2000:2:10:1")
    orders.append("110.0:engine:600:1:10:1")
    # 112..120s: idle then shut off with cooling metal ticks
    orders.append("112.0:engine:0:0:0:1")
    orders.append("115.0:engine:0:0:0:0")
    orders.append("115.2:hum:9:220")
    return orders


def render_engines(out_dir):
    """Render all three 2-minute engine prototypes to compare by ear."""
    os.makedirs(out_dir, exist_ok=True)
    for m in range(3):
        wav = os.path.join(out_dir, "engine_model_%d.wav" % m)
        render(wav, 120.0, engine_drive_script(m))
        lufs, pk = loudness(read_wav(wav))
        print("engine_model_%d.wav: %5.1f LUFS, peak %5.1f dBFS" % (m, lufs, pk))


def render_road(out_dir):
    """Render road surfaces, wind, drift, scrape, passing whooshes, and nearby vehicles with Doppler."""
    os.makedirs(out_dir, exist_ok=True)
    orders = ["0:room:0", "0:music:0", "0:engine:6000:5:160:1", "0:road:6000:-1"]
    surfaces = [
        (1, "asphalt"), (2, "wet"), (3, "concrete"), (4, "cobbles"),
        (5, "gravel"), (7, "salt"), (8, "snow"), (9, "ice"),
        (10, "steel"), (11, "water"), (12, "wood"),
    ]
    t = 0.0
    for surf_id, _ in surfaces:
        orders.append("%.2f:surface:%d:0:0:0" % (t, surf_id))
        if surf_id == 10:
            orders.append("%.2f:engine:6000:5:160:65" % t)   # magnet on steel
        elif surf_id == 11:
            orders.append("%.2f:engine:6500:5:180:129" % t)  # skirt on water
        else:
            orders.append("%.2f:engine:6000:5:160:1" % t)
        t += 2.6
    # Drift squeal sweeping angle and charge
    orders.append("%.2f:surface:1:80:1:0" % t)
    orders.append("%.2f:surface:1:160:2:0" % (t + 1.2))
    orders.append("%.2f:surface:1:245:3:0" % (t + 2.4))
    orders.append("%.2f:surface:1:0:0:0" % (t + 3.8))
    t += 4.2
    # Wall and rail scrape
    orders.append("%.2f:surface:1:0:0:180" % t)
    orders.append("%.2f:surface:1:0:0:450" % (t + 1.5))  # SCRAPE_RAIL | 194
    orders.append("%.2f:surface:1:0:0:0" % (t + 3.0))
    t += 3.5
    # Passing lamps, posts, oncoming cars, trucks
    for k, side in ((1, -90), (1, 90), (0, -60), (2, -100), (3, 100)):
        orders.append("%.2f:pass:%d:6800:%d" % (t, k, side))
        t += 0.9
    # Tunnel then open again
    orders.append("%.2f:room:2" % t)
    t += 3.0
    orders.append("%.2f:room:0" % t)
    t += 2.0
    # Nearby vehicles with Doppler pass-by (Haul, Moto, Cabrio, Patrol, Rally, Boat)
    orders.append("%.2f:engine:3000:3:110:1" % t)
    orders.append("%.2f:road:3000:-1" % t)
    for vkind in (4, 5, 2, 3, 6, 7):
        for step in range(25):
            dt = t + step * 0.12
            pos = -120 + step * 10  # -120m to +120m
            dist = abs(pos)
            closing = 6500 if pos < 0 else -6500
            orders.append("%.2f:other:0:%d:5500:%d:%d:40" % (dt, vkind, dist, closing))
        orders.append("%.2f:other:0:0:0:255:0:0" % (t + 3.1))
        t += 3.4
    wav = os.path.join(out_dir, "road_surfaces_and_doppler.wav")
    render(wav, t + 1.0, orders)
    lufs, pk = loudness(read_wav(wav))
    print("road_surfaces_and_doppler.wav: %5.1f LUFS, peak %5.1f dBFS" % (lufs, pk))


def render_radio(out_dir):
    """Render station search, tunnel radio, stall tearing, Lou, rivals, close voice, and pacenotes."""
    os.makedirs(out_dir, exist_ok=True)
    orders = ["0:room:0", "0:music:1", "0:layers:15"]
    # 2.5s: station search to cassette 2
    orders.append("2.5:tune:2")
    orders.append("3.0:layers:15")
    # 5.5s: Lou warm intro
    orders.append("5.5:say:0:1:Night Road, one hundred and four and a half.")
    # 9.5s: Odette wry line
    orders.append("9.5:say:1:5:Your trick. I kept it for you.")
    # 12.8s: Bram gruff line
    orders.append("12.8:say:2:2:Pull over, Seven. Still on the first engine?")
    # 16.5s: Lou reading the road (pacenotes: left low, right high, tightness by length, tightens rising)
    orders.append("16.5:music:0")
    orders.append("17.0:pace:-1:6:0")   # left 6 (low, short)
    orders.append("18.4:pace:1:6:0")    # right 6 (high, short)
    orders.append("19.8:pace:-1:2:0")   # left 2 (low, long)
    orders.append("21.8:pace:1:3:1")    # right 3 tightens (high, rising!)
    orders.append("24.0:pace:-1:4:5")   # left 4 tightens, don't cut
    orders.append("26.5:say:0:3:left four, tightens; don't cut")
    # 30.0s: tunnel thinning then stall tearing + close voice
    orders.append("30.0:music:1")
    orders.append("30.0:layers:15")
    orders.append("32.0:radio:255:230:0")
    orders.append("35.0:radio:255:0:220")
    orders.append("37.8:say:8:4:keep driving")
    orders.append("40.5:radio:255:0:0")
    wav = os.path.join(out_dir, "radio_and_voices.wav")
    render(wav, 43.0, orders)
    lufs, pk = loudness(read_wav(wav))
    print("radio_and_voices.wav: %5.1f LUFS, peak %5.1f dBFS" % (lufs, pk))


def render_effects(out_wav, list_path=None):
    """Render all 58 one-shot sound effects sequentially with timestamp index."""
    orders = ["0:room:0", "0:music:0"]
    lines = []
    t = 0.3
    for sfx_id, name, gap in SFX_LIST:
        orders.append("%.2f:effect:%d:230" % (t, sfx_id))
        lines.append("%6.2fs  sfx %2d  %s" % (t, sfx_id, name))
        t += gap
    # Also showcase left/right blinkers (ours and theirs) at the end
    orders.append("%.2f:blinker:-1:0" % t)
    lines.append("%6.2fs  blinker ours left" % t)
    t += 0.6
    orders.append("%.2f:blinker:1:0" % t)
    lines.append("%6.2fs  blinker ours right" % t)
    t += 0.6
    orders.append("%.2f:blinker:-1:1" % t)
    lines.append("%6.2fs  blinker theirs left" % t)
    t += 0.6
    orders.append("%.2f:blinker:1:1" % t)
    lines.append("%6.2fs  blinker theirs right" % t)
    t += 0.6
    render(out_wav, t + 1.0, orders)
    if list_path:
        with open(list_path, "w") as f:
            f.write("\n".join(lines) + "\n")
    lufs, pk = loudness(read_wav(out_wav))
    print("%s: %5.1f LUFS, peak %5.1f dBFS" % (os.path.basename(out_wav), lufs, pk))


def render_piece_layers(piece_id, out_wav):
    """Render a piece cycling smoothly through all its layers up and back down."""
    if piece_id >= 15:
        # Rival piece: 3 stages + overdrive
        orders = [
            "0:room:0", "0:music:%d" % piece_id, "0:layers:1",
            "16:layers:3", "32:layers:7", "48:layers:23", "62:layers:3",
        ]
        sec = 72.0
    else:
        # Cassette piece: stand -> roll -> cruise -> fast -> overdrive -> soft back down
        orders = [
            "0:room:0", "0:music:%d" % piece_id, "0:layers:1",
            "12:layers:3", "24:layers:7", "36:layers:15", "52:layers:31",
            "68:layers:15", "78:layers:3",
        ]
        sec = 88.0
    render(out_wav, sec, orders)
    lufs, pk = loudness(read_wav(out_wav))
    print("%s: %5.1f LUFS, peak %5.1f dBFS" % (os.path.basename(out_wav), lufs, pk))


def render_drive10(out_wav):
    """Render a 10-minute (600 s) realistic night drive across regions, cassettes,
    tunnels, drifts, overdrive, Odette duel, petrol station, and radio voices."""
    orders = ["0:room:5", "0:music:0", "0:surface:1:0:0:0"]
    # 0..10s: Garage opening — starter coughs twice, catches, garage door rolls up, radio tunes Coast
    orders.append("0.5:effect:1:230")
    orders.append("1.2:engine:0:0:35:1")
    orders.append("3.0:effect:45:210")  # garage door
    orders.append("5.5:room:0")
    orders.append("6.5:tune:1")
    orders.append("7.0:layers:1")
    orders.append("8.5:say:0:1:Evening, Seven. Night Road, one hundred and four and a half.")

    # Drive loop over 600 s in 0.5 s steps: realistic speed/gear/lamp-phase/layers/events
    pos_m = 0.0
    cur_layers = 1
    for i in range(20, 1200):
        t = i * 0.5
        # Determine driving segment
        if t < 120:
            # The Coast — Corniche bends, cruising -> fast -> overdrive -> drift hairpins
            tgt_spd = 5800 + 800 * math.sin(t * 0.09)
            if 55 < t < 72:
                tgt_spd = 8600
            elif 85 < t < 100:
                tgt_spd = 3600
            od = 2 if tgt_spd > 7600 else 0
            drift = 180 if (85 < t < 96) else (120 if (38 < t < 44) else 0)
            surf = 1
        elif t < 195:
            # Tune to Cassette 2 (Corniche synthwave), viaduct train, petrol station, tunnel
            if i == 240:
                orders.append("%.2f:tune:2" % t)
            tgt_spd = 6200 + 600 * math.sin(t * 0.11)
            od = 2 if (150 < t < 165) else 0
            if od:
                tgt_spd = 8700
            drift = 140 if (132 < t < 138) else 0
            surf = 3 if (138 < t < 155) else 1  # concrete viaduct with joints!
        elif t < 290:
            # Odette duel on the hairpins!
            if i == 390:
                orders.append("%.2f:music:15" % t)
                orders.append("%.2f:layers:1" % t)
                orders.append("%.2f:say:1:5:Your trick. I kept it for you." % (t + 0.5))
            if i == 450:
                orders.append("%.2f:layers:3" % t)
            if i == 510:
                orders.append("%.2f:layers:7" % t)
            tgt_spd = 5200 + 1800 * math.sin(t * 0.22)
            od = 2 if (260 < t < 274) else 0
            if od:
                tgt_spd = 8500
            drift = 210 if (math.sin(t * 0.22) < -0.55) else 0
            surf = 1
        elif t < 410:
            # Down to the Port: Cassette 3 (Harbour Bossa), cobbles, steel bridge, wet roads
            if i == 580:
                orders.append("%.2f:effect:58:225" % t)  # duel win
                orders.append("%.2f:tune:3" % (t + 2.0))
                orders.append("%.2f:say:0:1:Nice driving down the hairpins." % (t + 3.0))
            tgt_spd = 5600 + 700 * math.sin(t * 0.08)
            od = 0
            drift = 110 if (350 < t < 356) else 0
            surf = 4 if (310 < t < 328) else (10 if (345 < t < 370) else 2)
        elif t < 510:
            # Back up to the Pass: snow, Lou reading pacenotes!
            if i == 820:
                orders.append("%.2f:tune:1" % t)
                orders.append("%.2f:hum:0:160" % t)  # rain/snow
                orders.append("%.2f:hum:1:140" % t)  # wipers
            tgt_spd = 4600 + 900 * math.sin(t * 0.14)
            od = 0
            drift = 160 if (math.sin(t * 0.14) < -0.5) else 0
            surf = 8
        else:
            # Final sunrise run back along the coast, then gently slowing to stop
            if i == 1020:
                orders.append("%.2f:hum:0:0" % t)
                orders.append("%.2f:hum:1:0" % t)
                orders.append("%.2f:tune:2" % t)
            if t < 575:
                tgt_spd = 6400 + (2200 if 540 < t < 558 else 0)
                od = 2 if 540 < t < 558 else 0
                drift = 0
                surf = 1
            else:
                tgt_spd = max(0, int((590 - t) * 420))
                od = 0
                drift = 0
                surf = 5 if t > 582 else 1

        spd = int(tgt_spd)
        gear = 0 if spd < 200 else (1 if spd < 1600 else (2 if spd < 2800 else (3 if spd < 4200 else (4 if spd < 5600 else 5))))
        thr = 255 if od else (210 if drift else (165 if spd > 200 else 0))
        flags = (1 if t < 593 else 0) | od | (4 if drift else 0) | (64 if surf == 10 else 0)
        orders.append("%.2f:engine:%d:%d:%d:%d" % (t, spd, gear, thr, flags))
        pos_m += (spd / 100.0) * 0.5
        lamp_phase = int((pos_m % 30.0) / 30.0 * 4096) & 4095
        orders.append("%.2f:road:%d:%d" % (t, spd, lamp_phase))
        orders.append("%.2f:surface:%d:%d:%d:0" % (t, surf, drift, 2 if drift > 150 else (1 if drift else 0)))

        # Automatic driving layers for cassette pieces (not during Odette duel)
        if not (195 <= t < 290):
            want = 1
            if spd > 800: want |= 2
            if spd > 3200: want |= 4
            if spd > 5200: want |= 8
            if od: want |= 16
            if want != cur_layers:
                orders.append("%.2f:layers:%d" % (t, want))
                cur_layers = want

        # Periodic passing lamps at speed
        if spd > 4000 and (i % 7 == 0):
            orders.append("%.2f:pass:1:%d:%d" % (t, spd, -85 if (i & 1) else 85))

    # Set-piece highlights along the 10-minute drive
    orders.extend([
        "44.0:effect:12:215",       # drift boost
        "55.0:effect:13:220",       # overdrive on
        "72.0:effect:14:200",       # overdrive off
        "105.0:effect:18:225",      # petrol station bell!
        "105.4:effect:8:205",       # lamp back
        "140.0:hum:3:190",          # viaduct train beside us
        "154.0:hum:3:0",
        "172.0:room:2",             # tunnel!
        "172.0:radio:255:210:0",
        "186.0:room:0",
        "186.0:radio:255:0:0",
        "212.0:blinker:-1:1",       # Odette's warning blinker
        "212.4:blinker:-1:1",
        "213.5:effect:3:220",       # shunt!
        "235.0:effect:5:225",       # hit + lamp break
        "235.1:effect:7:220",
        "262.0:effect:4:225",       # shunt hit!
        "322.0:effect:39:190",      # distant ship horn in port
        "378.0:effect:16:200",      # flash headlights
        "378.3:effect:17:195",      # answering light
        "432.0:pace:-1:4:1",        # Lou pacenote: left 4 tightens
        "446.0:pace:1:2:4",         # Lou pacenote: right 2 don't cut
        "462.0:pace:-1:5:0",        # Lou pacenote: left 5
        "478.0:pace:1:3:1",         # Lou pacenote: right 3 tightens
        "593.5:hum:9:220",          # cooling ticks at the end
    ])

    render(out_wav, 600.0, orders)
    lufs, pk = loudness(read_wav(out_wav))
    print("drive_10min.wav: %5.1f LUFS, peak %5.1f dBFS" % (lufs, pk))


def parse_hear_log(lines, music=0, layers=0):
    """Parse play -hear stdout lines into (seconds, orders) at exact 60 Hz beat timing."""
    import re
    orders = []
    max_beat = 0
    saw_music = False
    cur_layers = -1
    pat_beat = re.compile(r"^\[(\d+)\]\s+(.*)$")
    pat_tell = re.compile(r"^beat\s+(\d+):")

    for raw in lines:
        line = raw.strip()
        if not line:
            continue
        mt = pat_tell.match(line)
        if mt:
            max_beat = max(max_beat, int(mt.group(1)))
            continue
        m = pat_beat.match(line)
        if not m:
            continue
        beat = int(m.group(1))
        rest = m.group(2)
        max_beat = max(max_beat, beat)
        t = beat / 60.0
        parts = rest.split()
        if not parts:
            continue
        cmd = parts[0]
        if cmd == "engine" and len(parts) >= 5:
            spd, gear, thr, flg = int(parts[1]), int(parts[2]), int(parts[3]), int(parts[4])
            orders.append("%.4f:engine:%d:%d:%d:%d" % (t, spd, gear, thr, flg))
            if music > 0 and layers == 0 and not saw_music:
                want = 1
                if spd > 800: want |= 2
                if spd > 3000: want |= 4
                if spd > 5000: want |= 8
                if flg & 2: want |= 16
                if want != cur_layers:
                    orders.append("%.4f:layers:%d" % (t, want))
                    cur_layers = want
        elif cmd == "road" and len(parts) >= 3:
            orders.append("%.4f:road:%d:%d" % (t, int(parts[1]), int(parts[2])))
        elif cmd == "surface" and len(parts) >= 5:
            orders.append("%.4f:surface:%d:%d:%d:%d" % (
                t, int(parts[1]), int(parts[2]), int(parts[3]), int(parts[4])))
        elif cmd == "pass" and len(parts) >= 7:
            orders.append("%.4f:pass:%d:%d:%d" % (t, int(parts[2]), int(parts[4]), int(parts[6])))
        elif cmd == "other" and len(parts) >= 7:
            orders.append("%.4f:other:%d:%d:%d:%d:%d:%d" % (
                t, int(parts[1]), int(parts[2]), int(parts[3]),
                int(parts[4]), int(parts[5]), int(parts[6])))
        elif cmd == "music" and len(parts) >= 2:
            saw_music = True
            orders.append("%.4f:music:%d" % (t, int(parts[1])))
        elif cmd == "tune" and len(parts) >= 2:
            saw_music = True
            orders.append("%.4f:tune:%d" % (t, int(parts[1])))
        elif cmd == "layers" and len(parts) >= 2:
            orders.append("%.4f:layers:%d" % (t, int(parts[1])))
        elif cmd == "lastlap" and len(parts) >= 2:
            orders.append("%.4f:lastlap:%d" % (t, int(parts[1])))
        elif cmd == "radio" and len(parts) >= 4:
            orders.append("%.4f:radio:%d:%d:%d" % (t, int(parts[1]), int(parts[2]), int(parts[3])))
        elif cmd == "say":
            ms = re.match(r"^say\s+who\s+(\d+)\s+mood\s+(\d+):\s*(.*)$", rest)
            if ms:
                orders.append("%.4f:say:%d:%d:%s" % (t, int(ms.group(1)), int(ms.group(2)), ms.group(3)))
        elif cmd == "saystop":
            orders.append("%.4f:saystop" % t)
        elif cmd == "pace" and len(parts) >= 7:
            orders.append("%.4f:pace:%d:%d:%d" % (t, int(parts[2]), int(parts[4]), int(parts[6])))
        elif cmd == "shout" and len(parts) >= 5:
            orders.append("%.4f:shout:%d:%d" % (t, int(parts[2]), int(parts[4])))
        elif cmd == "room" and len(parts) >= 2:
            orders.append("%.4f:room:%d" % (t, int(parts[1])))
        elif cmd == "hum" and len(parts) >= 4:
            orders.append("%.4f:hum:%d:%d" % (t, int(parts[1]), int(parts[3])))
        elif cmd == "effect" and len(parts) >= 4:
            orders.append("%.4f:effect:%d:%d" % (t, int(parts[1]), int(parts[3])))
        elif cmd == "bulb" and len(parts) >= 2:
            orders.append("%.4f:bulb:%d" % (t, int(parts[1])))
        elif cmd == "blinker" and len(parts) >= 5:
            orders.append("%.4f:blinker:%d:%d" % (t, int(parts[2]), int(parts[4])))
        elif cmd == "levels" and len(parts) >= 3:
            orders.append("%.4f:levels:%d:%d" % (t, int(parts[1]), int(parts[2])))

    if music > 0 and not saw_music:
        orders.insert(0, "0.0000:music:%d" % music)
        if layers > 0:
            orders.insert(1, "0.0000:layers:%d" % layers)
    seconds = max(1.0, max_beat / 60.0 + 0.5)
    return seconds, orders


def render_hear(log_path, out_wav, music=0, layers=0):
    """Render a play -hear log file into a WAV at exact 60 Hz picture timing."""
    with open(log_path) as f:
        lines = f.readlines()
    seconds, orders = parse_hear_log(lines, music=music, layers=layers)
    render(out_wav, seconds, orders)
    lufs, pk = loudness(read_wav(out_wav))
    print("%s: %.1fs, %5.1f LUFS, peak %5.1f dBFS (%d events)" % (
        os.path.basename(out_wav), seconds, lufs, pk, len(orders)))


def render_play(script_path, out_wav, music=0, layers=0):
    """Run the host script player with -hear and render its output into out_wav."""
    play_bin = os.environ.get("PLAY", os.path.join(ROOT, "build", "host", "play"))
    data_root = os.environ.get("ROOT", ROOT)
    os.makedirs(WORK, exist_ok=True)
    log_path = os.path.join(WORK, "hear_log.txt")
    cmd = [play_bin, "-root", data_root, "-hear", script_path]
    proc = subprocess.run(cmd, stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True, check=True)
    with open(log_path, "w") as f:
        f.write(proc.stdout)
    render_hear(log_path, out_wav, music=music, layers=layers)


def check_clashes():
    """Check every pair of simultaneous layers in every piece for minor-second clashes."""
    sys.path.insert(0, HERE)
    import gen_music
    pieces = gen_music.collect()
    total = 0
    for pid, p in sorted(pieces.items()):
        if len(p.tracks) < 2:
            continue
        pair_clashes = []
        for a in range(len(p.tracks)):
            for b in range(a + 1, len(p.tracks)):
                ta = p.tracks[a].notes
                tb = p.tracks[b].notes
                hits = 0
                for na in ta:
                    if 10 <= na[2] <= 13:
                        continue
                    sa, ea, pa = na[0], na[0] + na[1], na[3] % 12
                    for nb in tb:
                        if 10 <= nb[2] <= 13:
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
                    total += hits
        status = "OK" if not pair_clashes else "CLASHES: " + ", ".join("L%d-L%d:%d" % x for x in pair_clashes)
        print("%-22s %s" % (PIECE_NAMES.get(pid, str(pid)), status))
    print("Total cross-layer minor-second clashes: %d" % total)
    return total


def main():
    a = sys.argv[1:]
    if not a:
        sys.exit(__doc__)
    cmd = a[0]
    if cmd == "build":
        build()
    elif cmd == "engines":
        render_engines(a[1])
    elif cmd == "road":
        render_road(a[1])
    elif cmd == "radio":
        render_radio(a[1])
    elif cmd == "effects":
        render_effects(a[1], a[2] if len(a) > 2 else None)
    elif cmd == "piece":
        pid = int(a[1])
        sec = float(a[2])
        out = a[3]
        orders = ["0:room:0", "0:music:%d" % pid]
        if len(a) > 4:
            orders.append("0:layers:%d" % int(a[4], 0))
        render(out, sec, orders)
    elif cmd == "hear":
        render_hear(a[1], a[2], int(a[3]) if len(a) > 3 else 0, int(a[4], 0) if len(a) > 4 else 0)
    elif cmd == "play":
        render_play(a[1], a[2], int(a[3]) if len(a) > 3 else 0, int(a[4], 0) if len(a) > 4 else 0)
    elif cmd == "drive10":
        render_drive10(a[1])
    elif cmd == "all":
        out_dir = a[1]
        os.makedirs(out_dir, exist_ok=True)
        render_road(out_dir)
        render_radio(out_dir)
        render_effects(os.path.join(out_dir, "effects.wav"), os.path.join(out_dir, "effects.txt"))
        sys.path.insert(0, HERE)
        import gen_music
        for pid in sorted(gen_music.collect().keys()):
            name = PIECE_NAMES.get(pid, "piece_%d" % pid)
            render_piece_layers(pid, os.path.join(out_dir, "%02d_%s.wav" % (pid, name)))
    elif cmd == "loudness":
        for path in a[1:]:
            lufs, pk = loudness(read_wav(path))
            print("%-42s %6.1f LUFS  peak %5.1f dBFS" % (os.path.basename(path), lufs, pk))
    elif cmd == "picture":
        picture(a[1], a[2], float(a[3]) if len(a) > 3 else 0.0, float(a[4]) if len(a) > 4 else None)
    elif cmd == "clashes":
        check_clashes()
    else:
        sys.exit(__doc__)


if __name__ == "__main__":
    main()
