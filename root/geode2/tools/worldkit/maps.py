"""Survey the largest open interval in each column so the geode's outer
shell never hides the interior. Sections retain every gallery and overhang.
"""
from pathlib import Path
import numpy as np
from PIL import Image, ImageDraw, ImageFont
from blocks import BLOCKS
from .canvas import SIZE, HEIGHT, block

INK = "#12202b"
PAPER = "#f3eddb"
GOLD = "#ffcb65"
SCALE = 4
PANEL = SIZE*SCALE


def colour(b):
    """Keep the same stone, wood and water colours on plans and sections."""
    hues = dict(green="299885", blue="417cb8", white="c9dbe0", yellow="dcad49",
                violet="945baa", red="c14d43", opal="9ad3c8", black="3a4353",
                sky="91ceed", pale="ecd9b1")
    special = dict(air="132330", water="247caa", fall="5cbed9", lava="f46535",
                   moss="80a367", mossrock="668675", meadow="9eae62", grass="87ae67",
                   old_window="ffd674", path="c3a16e", lantern="fff297", glowcap="64ffcc",
                   old_roof="a26449", old_slab="d4c4ac", brass="ecaa48", old_tile="dfb071")
    digs = dict(soft="987654", wood="966245", stone="73808d", shell="384657",
                old="b19b87", none="557562", hard="535158")
    c = special.get(b.name, hues.get(b.name.split("_")[-1], digs[b.dig]))
    return list(bytes.fromhex(c))


PALETTE = np.array([colour(b) for b in BLOCKS], np.uint8)


def surfaces(w):
    """Scan one horizontal plane at a time for the tallest air gap."""
    length = np.zeros(w.region.shape, np.int16)
    best, roof = length.copy(), length.copy()
    for y in range(HEIGHT):
        length += 1
        length[w.type[:, :, y] != 0] = 0
        roof[length > best] = y+1
        np.maximum(best, length, out=best)
    return roof-best-1, np.where(best > 0, roof, HEIGHT)


def font(size):
    """Allow headless builders without a system font package."""
    try:
        return ImageFont.truetype("DejaVuSans.ttf", size)
    except OSError:
        return ImageFont.load_default(size=size)


def plan(w, h, sections=()):
    """Combine material tint with relief, five-block contours and survey ticks."""
    ids = np.take_along_axis(w.type, h.clip(0, HEIGHT-1)[..., None], 2)[..., 0]
    dx, dz = np.gradient(h.astype(float))
    shade = .72 + h/220 + np.clip((dx+dz)*.09, -.26, .28)
    contour = (np.diff(h//5, axis=0, prepend=h[:1]//5) != 0) | (np.diff(h//5, axis=1, prepend=h[:, :1]//5) != 0)
    shade[contour] *= .78
    rgb = np.clip(PALETTE[ids] * shade[..., None], 0, 255).astype(np.uint8)
    rgb[(h < 0) | (h >= HEIGHT)] = PALETTE[0]
    im = Image.fromarray(rgb.transpose(1, 0, 2)).resize((PANEL, PANEL), Image.Resampling.NEAREST)
    d = ImageDraw.Draw(im, "RGBA")
    small = font(14)
    for at in range(20, SIZE, 20):
        p = at*SCALE
        for x, y in ((p, 3), (3, p)):
            d.text((x, y), str(at), font=small, fill=PAPER)
        d.line((p, 0, p, PANEL), fill=(255, 255, 255, 30))
        d.line((0, p, PANEL, p), fill=(255, 255, 255, 30))
    # Section ticks stay faint under the marks. The letters identify the
    # starting end so a reversed or diagonal chord remains unambiguous.
    for i, (a, b) in enumerate(sections):
        start = np.array(a)*SCALE+SCALE//2
        finish = np.array(b)*SCALE+SCALE//2
        count = max(1, int(np.linalg.norm(finish-start)/14))
        for p, q in np.linspace(start, finish, 2*count).reshape(count, 2, 2):
            d.line((*p, *q), fill=(255, 220, 145, 105))
        x, z = np.clip(start, 40, PANEL-40)
        d.text((x, z), chr(65+i), anchor="mm", font=font(17), fill=GOLD, stroke_fill=INK, stroke_width=2)
    occupied = []
    # Reserve the scarce label space near a busy house for destinations
    # before furniture. All props still have dots at their true positions.
    priority = ("start","lamp","sun","heart","exit","mote","keepsake","shard","signal")
    order = {name:i for i,name in enumerate(priority)}
    for mark in sorted(w.marks,key=lambda m:order.get(m.kind,len(order))):
        x, z = round(mark.x*SCALE), round(mark.z*SCALE)
        c = GOLD if mark.kind in ("sun", "lamp") else PAPER
        d.ellipse((x-6, z-6, x+6, z+6), fill=c, outline=INK, width=2)
        for off in (-20, 2, -40, 22, -60, 42):
            left = min(PANEL-8-small.getlength(mark.label), x+7)
            box = d.textbbox((left, z+off), mark.label, font=small, stroke_width=2)
            if 0 <= box[1] and box[3] < PANEL and not any(
                    box[0] < r and box[2] > l and box[1] < b and box[3] > t
                    for l, t, r, b in occupied):
                d.text((left, z+off), mark.label, font=small, fill=c, stroke_width=2, stroke_fill=INK)
                occupied.append(box)
                break
    return im


def section(w, a, b):
    """Sample an arbitrary x,z chord at its true length, looking across it."""
    points = np.rint(np.linspace(a, b, 1+round(np.linalg.norm(np.subtract(a, b))))).astype(int)
    if np.any((points < 0) | (points >= SIZE)):
        raise ValueError(f"section {a} to {b} leaves the world")
    data = w.type[points[:, 0], points[:, 1]].T[::-1]
    return Image.fromarray(PALETTE[data]).resize((len(points)*SCALE, HEIGHT*SCALE), Image.Resampling.NEAREST)


def maps(w, directory, sections=None, waterline=None):
    """Lay out two plans and one row per pair of named section lines."""
    path = Path(directory) / f"{w.name}.png"
    path.parent.mkdir(parents=True, exist_ok=True)
    if sections is None:
        sections = [((0, 120), (239, 120)), ((120, 0), (120, 239))]
    pad, row = 32, HEIGHT*SCALE+72
    sheet = Image.new("RGB", (2*PANEL+3*pad, PANEL+168+row*((len(sections)+1)//2)), INK)
    d = ImageDraw.Draw(sheet)
    d.text((pad, 16), w.name.upper(), fill=GOLD, font=font(38))
    d.text((sheet.width-pad, 30), "x east    z south     /     grid 20 m     /     contours 5 m", anchor="ra", font=font(21), fill=PAPER)
    floor, roof = surfaces(w)
    title = "CEILING"
    # The open island has no ceiling to survey. For flooded hollows keep
    # the ceiling by default and offer a second sheet cut at the waterline.
    if w.name == "island" or waterline is not None:
        level = 30 if waterline is None else waterline
        if not 1 <= level <= HEIGHT:
            raise ValueError(f"survey waterline {level} outside 1..{HEIGHT}")
        submerged = w.type[:,:,:level]
        rock = (submerged != 0) & (submerged != block("water"))
        roof = np.where(rock.any(2),level-1-rock[:,:,::-1].argmax(2),-1)
        title = f"BELOW y {level}"
    for i, h in enumerate((floor, roof)):
        x = pad + i*(PANEL+pad)
        d.text((x, 79), ("FLOOR", title)[i], fill=PAPER, font=font(21))
        valid = h[(h >= 0) & (h < HEIGHT)]
        if valid.size:
            d.text((x+PANEL, 81), f"y  {valid.min()} – {valid.max()} m", anchor="ra", fill=PAPER, font=font(18))
        sheet.paste(plan(w, h, sections), (x, 120))
    for i, (a, b) in enumerate(sections):
        x = pad + (i%2)*(PANEL+pad)
        y = PANEL+148 + (i//2)*row
        d.text((x, y), f"{chr(65+i)}     {a}  to  {b}", fill=GOLD, font=font(21))
        panel = section(w, a, b)
        panel.thumbnail((PANEL, HEIGHT*SCALE), Image.Resampling.NEAREST)
        ticks = ImageDraw.Draw(panel, "RGBA")
        for level in range(20, HEIGHT, 20):
            at = round(panel.height*(1-level/HEIGHT))
            ticks.line((0, at, panel.width, at), fill=(255, 255, 255, 30))
            ticks.text((4, at-2), str(level), anchor="lb", font=font(14), fill=PAPER,
                       stroke_width=1, stroke_fill=INK)
        sheet.paste(panel, (x, y+40))
    sheet.save(path)
    return path
