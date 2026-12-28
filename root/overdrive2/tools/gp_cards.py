"""What the pages of the Grand Prix show of its tracks: a small view of each, taken in a race, and its plan. They go to
tools/pictures/tracks, from where tools/icons.py takes them into data/icons.dat.

    python tools/gp_cards.py PLAY [NAME ...]      PLAY: the script player for this machine (tools/host/play.c)

VIEWS says where each picture is taken: metres along the lap, metres right of the middle, seconds of driving on from there.
"""
import pathlib
import struct
import subprocess
import sys
import tempfile
from PIL import Image, ImageDraw, ImageFilter

ROOT = pathlib.Path(__file__).resolve().parents[1]
OUT = ROOT / "tools/pictures/tracks"
VIEWS = {"test": (355, -2, 1), "corniche": (1765, 0, 1), "harbour": (1251, 0, 1), "mile": (222, 0, 1), "salt": (1594, 0, 1),
         "signal": (737, 0, 1), "docks": (1080, 0, 1), "ferry": (51, 0, 1), "rain": (1765, 0, 1),
         "eleven": (1422, 0, 1), "gondola": (394, 0, 1), "hotel": (1422, 0, 1), "ice": (1594, 0, 1),
         "drowned": (565, 0, 1), "pipes": (1937, 0, 1), "spiral": (908, 0, 1), "night": (2920, 0, 1)}


def view(play, name):
    """A picture of the track without anything over it, cut to the shape of a card."""
    at, side, on = VIEWS.get(name, (200, 0, 1))
    with tempfile.TemporaryDirectory(dir=ROOT / "build") as d:
        script = pathlib.Path(d) / "s.txt"
        script.write_text(f"gp {name} 1 6\ngp bare\ngp place {at} {side} 45\ngp drive good {on}\nshot x\n")
        subprocess.run([play, "-root", ROOT, "-pics", d, script], check=True, stdout=subprocess.DEVNULL)
        im = Image.open(pathlib.Path(d) / "x.png").convert("RGB")
    w, h = im.size
    # The plan of the lap covers the lower right corner of the card, so the car has to stand on the left.
    left = int(w * .22)
    cut = int((w - left) * 60 / 96)
    top = int((h - cut) * .56)
    return im.crop((left, top, w, top + cut)).resize((96, 60), Image.LANCZOS)


def plan(name):
    """The lap from above, drawn from the road file: the things of the kind `follow` say which edges it has."""
    d = (ROOT / f"data/gp_{name}.road").read_bytes()
    h = struct.unpack("<40i", d[:160])
    edges, samples, things, line = [], h[16], {}, None
    for i in range(h[12]):
        t = struct.unpack_from("<2hi2h3i2h2i8h", d, h[24] + i * 52)
        if t[0] == 14:
            things[t[12]] = (t[1], t[13])
        if t[0] == 20:
            line = (t[5], t[6])
    points = []
    for order in sorted(things):
        e, back = things[order]
        first, count = struct.unpack_from("<2i", d, h[15] + e * 96)
        row = [struct.unpack_from("<2i", d, samples + (first + k) * 40) for k in range(count)]
        points += row[::-1] if back else row
    k = 8
    xs, ys = [p[0] for p in points], [p[1] for p in points]
    wide, high = max(xs) - min(xs), max(ys) - min(ys)
    turned = high > wide * 1.25
    if turned:
        points = [(y, -x) for x, y in points]
        line = (line[1], -line[0]) if line else None
        xs, ys = [p[0] for p in points], [p[1] for p in points]
        wide, high = high, wide
    s = min(42 / max(wide, 1), 34 / max(high, 1)) * k
    at = lambda p: (24 * k + (p[0] - (max(xs) + min(xs)) / 2) * s, 20 * k - (p[1] - (max(ys) + min(ys)) / 2) * s)
    im = Image.new("RGBA", (48 * k, 40 * k), (0, 0, 0, 0))
    pen = ImageDraw.Draw(im)
    pts = [at(p) for p in points] + [at(points[0])]
    pen.line(pts, (20, 16, 34, 255), int(4.6 * k), joint="curve")
    pen.line(pts, (255, 232, 170, 255), int(2.2 * k), joint="curve")
    if line:
        x, y = at(line)
        pen.ellipse((x - 2.4 * k, y - 2.4 * k, x + 2.4 * k, y + 2.4 * k), (255, 84, 70, 255))
    return im.resize((48, 40), Image.LANCZOS)


if __name__ == "__main__":
    names = sys.argv[2:] or sorted(p.stem[3:] for p in (ROOT / "data").glob("gp_*.road"))
    OUT.mkdir(exist_ok=True)
    for name in names:
        view(sys.argv[1], name).save(OUT / f"{name}.png")
        plan(name).save(OUT / f"{name}_plan.png")
        print(name)
