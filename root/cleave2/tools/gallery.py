"""Shows materials and props the way the game does: builds a room, computes its
light and draws a sheet of pictures.

    python3 tools/gallery.py OUT.png [key=value ...]

    floor= ceil= walls= n= e= s= w=   materials of the room (names of
                        materials.py; n e s w: single walls)
    size=10,12,5        its inner size in metres: east, north, up
    lamp=NAME           material of the light tiles in the ceiling, or none
    props=a,b,c         models of props.py; each also gets a picture of its own
    glow=X,Y,Z,R,G,B    a small light of its own colour, metres and strength (~0.5)
    window=N            a window 4 x 3 m in the north wall to painted sky N
                        (data/skyN.dat), light=R,G,B of that sky, default 1.2,1.3,1.5
    sun=X,Y,Z,R,G,B     the way to the sun and its light
    exposure=1.0        all light times this
    ambient=0.01        light that reaches everything
    off=1               the props' signals are not on
    way=+x              which way is up for whoever looks at it: +x .. -z (for the wheel)
    zoom=2              size of the pictures

It needs `make host` once (gcc with 32 bit support), and the files that gentex.py,
gen_things.py and props.py write.
"""
import math
import os
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
from carve import Place
from PIL import Image, ImageDraw


def main():
    if len(sys.argv) < 2 or "=" in sys.argv[1]:
        sys.exit(__doc__)
    a = {"floor": "floor", "ceil": "basalt", "walls": "plain", "size": "10,12,5", "lamp": "lamp", "exposure": "1", "ambient": "0.01"}
    for s in sys.argv[2:]:
        k, _, v = s.partition("=")
        a[k] = v
    nx, ny, nz = (int(v) for v in a["size"].split(","))
    c = Place("GALLERY", nx + 4, ny + 4, nz + 4, exposure=float(a["exposure"]), ambient=(float(a["ambient"]),) * 3)
    x0, y0, z0, x1, y1, z1 = 2, 2, 2, 2 + nx, 2 + ny, 2 + nz
    c.room(x0, y0, z0, x1, y1, z1, floor=a["floor"], ceil=a["ceil"], walls=a["walls"], **{k: a[k] for k in "nesw" if k in a})
    if a["lamp"] != "none":
        for y in range(y0 + 1, y1 - 1, 4):
            c.lamps(x0 + nx // 2 - 1, y, x0 + nx // 2 + 1, y + 1, z1, a["lamp"])
    if "window" in a:
        w = x0 + nx // 2
        c.paint(w - 2, y1, z0 + 1, w + 2, y1 + 1, min(z0 + 4, z1), "-y", "sky")
        light = [float(v) for v in a.get("light", "1.2,1.3,1.5").split(",")]
        sun = None
        if "sun" in a:
            v = [float(t) for t in a["sun"].split(",")]
            sun = (v[:3], v[3:6], 1.5)
        c.sky(int(a["window"]), light, [t * 0.8 for t in light], sun)
    if "glow" in a:
        c.add("glow " + a["glow"].replace(",", " "))
    c.add("start at=%g,%g,%g p0=90" % (x0 + 1, y0 + 1, z0))
    script = ["wait 300" if "off" not in a else "wait 5"]
    names = [p for p in a.get("props", "").split(",") if p]
    spots = []
    for i, name in enumerate(names):
        x, y = x0 + 1.5 + (i % 2) * (nx - 3), y0 + 2 + (i // 2) * 2.2
        if y > y1 - 1:
            sys.exit("gallery: no room for so many props; make it longer: size=10,%d,5" % (ny + 4))
        yaw = 0 if i % 2 == 0 else 180
        import json
        size = json.load(open(os.path.join(HERE, "props.json")))[name]
        hang = size["low"] > size["high"]
        c.prop(name, x, y, z1 if hang else z0, yaw, "in=never" if "off" in a else "")
        spots.append((name, x, y, z1 - size["low"] / 200 if hang else z0 + size["high"] / 200, yaw, max(size["side"], (size["low"] + size["high"]) / 2) / 100))
    views = [("room", x0 + 0.6, y0 + 0.6, z0 + 1.6, 62, -4), ("back", x1 - 0.6, y1 - 0.6, z0 + 1.6, 242, -4),
             ("floor", x0 + nx / 2, y0 + 1, z0 + 1.6, 90, -45), ("wall", x0 + 1.6, y0 + ny / 2, z0 + 1.6, 180, 0), ("north", x0 + nx / 2, y0 + 2, z0 + 1.6, 90, 5)]
    for name, x, y, z, yaw, r in spots:
        t = math.radians(yaw + 28)
        far = min(max(0.9, r * 2.3), nx - 3.2)
        eye = (x + far * math.cos(t), y + far * math.sin(t) * 0.9, min(max(z + 0.35 * far, z0 + 0.4), z1 - 0.3))
        flat = math.hypot(x - eye[0], y - eye[1])
        views.append((name, *eye, math.degrees(math.atan2(y - eye[1], x - eye[0])), math.degrees(math.atan2(z - eye[2], flat))))
    script += ["cam v%02d_%s %.3f %.3f %.3f %.2f %.2f" % (i, v[0], *v[1:]) for i, v in enumerate(views)]
    root = os.path.dirname(HERE)
    host = os.path.join(root, "build", "host")
    with tempfile.TemporaryDirectory() as tmp:
        with open(tmp + "/g.txt", "w") as f:
            f.write(c.text())
        with open(tmp + "/g.play", "w") as f:
            f.write("\n".join(script) + "\n")
        subprocess.run([host + "/mklevel", tmp + "/g.txt", tmp + "/g.lvl"], check=True, env=dict(os.environ, OMP_NUM_THREADS="4"))
        subprocess.run([host + "/play", tmp + "/g.lvl", tmp + "/g.play", "-o", tmp], check=True, cwd=root)
        zoom = int(a.get("zoom", 2))
        w, h = 320 * zoom, 236 * zoom
        cols = 3 if len(views) > 4 else 2
        sheet = Image.new("RGB", (cols * w, (len(views) + cols - 1) // cols * (h + 12)))
        d = ImageDraw.Draw(sheet)
        for i, v in enumerate(views):
            im = Image.open("%s/v%02d_%s.png" % (tmp, i, v[0])).convert("RGB").resize((w, h), Image.NEAREST)
            at = (i % cols * w, i // cols * (h + 12))
            sheet.paste(im, (at[0], at[1] + 12))
            d.text((at[0] + 4, at[1]), v[0], fill=(255, 220, 120))
        sheet.save(sys.argv[1])
    print(sys.argv[1], sheet.size)


if __name__ == "__main__":
    main()
