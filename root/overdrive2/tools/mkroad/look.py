"""Plot the compiled road net, including the actual split chunks and lamps.
North is up. The file can be named directly or by region name under data/.
"""
import argparse
from math import floor, log10, sin, cos, pi, ceil
from pathlib import Path
from struct import unpack_from

from PIL import Image, ImageDraw, ImageFont

ROOT = Path(__file__).resolve().parents[2]
UNITS = 256
EDGE_WIDE = 8
WIDE_PER_M = 8
DIRECTION = 16384
SAMPLE_M = 4
INK = '#ebf3f5'
BACKGROUND = '#101d29'
BOUNDS = '#334857'
ROADS = ('#6cdad6', '#b3a3ff', '#ffa377', '#a0d69d', '#70baff')
JUNCTION = '#ff6388'
LAMP = '#ffdc75'


def read(path):
    """Walk mapped tables at the byte offsets in road_format.h, including empty runs."""
    data = path.read_bytes()
    h = unpack_from('<41i', data)
    if data[:4] != b'OVD2' or h[1] != 1 or len(data) != h[2]:
        raise ValueError(f'{path} is not an OVD2 version 1 region of the declared length')
    roads, boxes, lamps, junctions = [], [], [], []
    for i in range(h[3]):
        at = h[15] + i*96
        first, count, off, flags = unpack_from('<3ih', data, at)
        width = WIDE_PER_M if flags & EDGE_WIDE else UNITS
        name = data[h[25]+off:].split(b'\0', 1)[0].decode() if off >= 0 else f'#{i}'
        points = []
        for j in range(first, first+count):
            x, y, _, ax, ay, az, ux, uy, uz, left, right = unpack_from('<3i8h', data, h[16]+j*40)
            dx, dy = (ay*uz-az*uy)/DIRECTION**2, (az*ux-ax*uz)/DIRECTION**2
            curl = unpack_from('<h', data, h[16]+j*40+38)[0]/DIRECTION
            section = [(x/UNITS+dx*k/width, y/UNITS+dy*k/width) for k in (-left, 0, right)]
            if curl:
                # Use the transverse silhouette, since pipe lips meet overhead.
                lo,hi = -left/width,right/width
                n = max(2,ceil((hi-lo)*abs(curl)*16/pi))
                arc = []
                for k in range(n+1):
                    angle = (lo+(hi-lo)*k/n)*curl
                    length,rise = sin(angle)/curl,(1-cos(angle))/curl
                    arc.append((x/UNITS+dx*length+ux*rise/DIRECTION,
                                y/UNITS+dy*length+uy*rise/DIRECTION))
                section[0],section[2] = min(arc,key=lambda p:p[0]*dx+p[1]*dy),max(arc,key=lambda p:p[0]*dx+p[1]*dy)
            points.append(section)
        roads.append((name, points))
        for end in (0, 1):
            if unpack_from('<h', data, at+16+36*end)[0] >= 0:
                junctions.append(points[-end][1])
    for i in range(h[5]):
        x, y, _, _, corner, _, _, lamp, count, _, _, _, n = unpack_from('<8i5h', data, h[17]+i*48)
        scale = unpack_from('<h', data, h[17]+i*48+44)[0]
        extents = []
        for table, begin, size, step in [(h[18], corner, count, 1 << scale), (h[22], lamp, n, 1)]:
            for j in range(begin, begin+size):
                a, b = unpack_from('<hh', data, table+j*12)
                p = ((x+a*step)/UNITS, (y+b*step)/UNITS)
                extents.append(p)
                if table == h[22]:
                    lamps.append(p)
        if extents:
            xx, yy = zip(*extents)
            boxes.append(((min(xx), max(yy)), (max(xx), min(yy))))
    return roads, boxes, lamps, junctions


def plan(path, output, size):
    """Draw the network over a metre grid, labelling each edge near its midpoint."""
    roads, boxes, lamps, junctions = read(path)
    xx, yy = zip(*([p for _, line in roads for section in line for p in section] +
                   [p for box in boxes for p in box]))
    scale = size / max(max(xx)-min(xx), max(yy)-min(yy), 1)
    width = max(760, round((max(xx)-min(xx))*scale)+180)
    height = max(540, round((max(yy)-min(yy))*scale)+220)
    canvas = Image.new('RGB', (width, height), BACKGROUND)
    draw = ImageDraw.Draw(canvas)
    title = ImageFont.load_default(size=25)
    font = ImageFont.load_default(size=16)
    small = ImageFont.load_default(size=14)

    def xy(p):
        """Flip north into screen coordinates while keeping the two scales equal."""
        return (round(width/2+(p[0]-cx)*scale), round(height/2+16-(p[1]-cy)*scale))

    cx, cy = (min(xx)+max(xx))/2, (min(yy)+max(yy))/2
    unit = 10**floor(log10(125/scale))
    step = next(k*unit for k in (1, 2, 5, 10) if k*unit*scale >= 90)
    for axis, values in enumerate((xx, yy)):
        for i in range(floor(min(values)/step), floor(max(values)/step)+2):
            a = i*step
            x, y = xy((a, a))
            if not axis and 38 < x < width-38:
                draw.line((x, 88, x, height-44), '#213240')
                draw.text((x, height-39), f'{a:g}', '#7c96a8', small, anchor='mt')
            elif axis and 96 < y < height-58:
                draw.line((60, y, width-36, y), '#213240')
                draw.text((54, y), f'{a:g}', '#7c96a8', small, anchor='rm')
    for lo, hi in boxes:
        draw.rectangle((xy(lo), xy(hi)), outline=BOUNDS)
    for i, (_, line) in enumerate(roads):
        colour = ROADS[i % len(ROADS)]
        for a, b in zip(line, line[1:]):
            draw.polygon([xy(a[0]), xy(b[0]), xy(b[2]), xy(a[2])], colour)
        draw.line([xy(p[1]) for p in line], '#224657' if scale > 1 else colour, width=1 if scale > 1 else 4)
    for points, radius, colour in [(lamps, 3 if scale > .3 else 1, LAMP), (junctions, 6, JUNCTION)]:
        for p in points:
            x, y = xy(p)
            draw.ellipse((x-radius, y-radius, x+radius, y+radius), colour, BACKGROUND)

    # Reserve every cross-section before placing labels so a short edge
    # cannot obscure the fork that gives it a name.
    occupied = []
    for _, line in roads:
        for section in line:
            px, py = zip(*(xy(p) for p in section))
            occupied.append((min(px)-6, min(py)-6, max(px)+6, max(py)+6))
    for i, (name, line) in enumerate(roads):
        x, y = xy(line[len(line)//2][1])
        text = f'{name}   {(len(line)-1)*SAMPLE_M} m'
        w = round(draw.textlength(text, font))+20
        for attempt in range(80):
            sign = 1 if (x >= width/2) != bool(attempt%2) else -1
            gap = 35 + (attempt//10)*30
            offset = (-1, 1, -2, 2, 0)[(attempt//2)%5]
            left = max(10, min(width-w-10, x+gap if sign>0 else x-w-gap))
            top = max(90, min(height-76, y-15+offset*40))
            if all(left+w < a or left > c or top+32 < b or top > d for a,b,c,d in occupied):
                break
        box = (left, top, left+w, top+30)
        occupied.append(box)
        colour = ROADS[i % len(ROADS)]
        draw.line((x, y, left if left>x else left+w, top+15), colour, width=2)
        draw.rounded_rectangle(box, radius=5, fill=BACKGROUND, outline=colour)
        draw.text((left+10, top+15), text, INK, font, anchor='lm')
    draw.text((24, 16), path.stem.upper(), INK, title)
    draw.text((width-24, 22), f'NORTH UP     /     GRID {step:g} m', INK, small, anchor='rt')
    x = 24
    for label, colour in [(f"{len(roads)} {'edge' if len(roads)==1 else 'edges'}", ROADS[0]), ('Junctions', JUNCTION),
                          (f'{len(lamps)} lamps', LAMP), (f'{len(boxes)} chunk bounds', '#7390a1')]:
        draw.rectangle((x, 60, x+10, 70), colour)
        draw.text((x+18, 65), label, INK, small, anchor='lm')
        x += round(draw.textlength(label, small))+48
    output.parent.mkdir(parents=True, exist_ok=True)
    canvas.save(output, format='PNG')
    print(output)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('name')
    parser.add_argument('-o', type=Path, help='PNG path (default build/NAME-plan.png)')
    parser.add_argument('-size', type=int, default=1200, help='pixels along the longer map axis')
    args = parser.parse_args()
    region = Path(args.name) if args.name.endswith('.road') else ROOT/'data'/f'{args.name}.road'
    if not 200 <= args.size <= 8000:
        parser.error('expected -size in 200..8000')
    plan(region, args.o or ROOT/'build'/f'{region.stem}-plan.png', args.size)
