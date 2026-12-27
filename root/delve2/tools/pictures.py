"""Build the DELVE 2 picture file and inspect its indexed, page-aligned data.
Only the catalogue order assigns numbers. The sheet uses the packed colours,
including the light floors, so it also tests the result of palette reduction.
"""
import argparse
import json
from pathlib import Path
import struct

import numpy as np
from PIL import Image, ImageDraw

from pictures import workings, halls, common, house, murals, chalk, marks, sea, grove, quiet, town, doors, chapel, rooms, dawn, windows, lane, canopy, stages, eye

ROOT = Path(__file__).resolve().parents[1]
ART = ROOT/'tools/pictures'
GROUPS = [workings, halls, common, house, murals, chalk, marks, sea, grove, quiet, town, doors, chapel, rooms, dawn, windows, lane, canopy, stages, eye]
PAGE = 4096
MAGIC = 0x58455444
LEVELS = (0, 16, 20, 24, 28, 31)
ROOMS = [('brick_old', 'slate_floor', 'rock_brown', 'timber'),
         ('lime_big', 'floor_mosaic', 'ceiling_star', 'lime_trim'),
         ('iron_plate', 'lava_crust', 'soot', 'rust'),
         ('paper_rose', 'carpet', 'ceiling_plaster', 'wainscot'),
         ('mural_03', 'floor_flags', 'ceiling_star', 'lime_trim'),
         ('chalk_01', 'slate_floor', 'rock_brown', 'timber'),
         ('board_1', 'planks', 'rock_brown', 'timber'),
         ('wave_stone', 'sand_marble', 'water', 'shell'),
         ('bark_sleeve', 'ground_silver', 'ceiling_painted', 'moss_violet'),
         ('rock_chalk', 'rock_rough', 'rock_rough', 'coat'),
         ('wall_town', 'cobble', 'roof_slate', 'timber'),
         ('door_order', 'floor_flags', 'ceiling_star', 'lime_trim_2')]


# Compute every level directly from the painting in linear light. Hidden pixels
# carry no colour. Rank partial coverage to retain fine strokes at a distance.
def copies(rgb, glow, holes):
    size = len(rgb)
    for side in (16, 32, 64, 128):
        if side > size:
            break
        step = size//side
        blocks = (side, step, side, step)
        coverage = (~holes).reshape(blocks).mean((1, 3))
        weight = np.maximum(coverage, 1/step**2)
        col = (rgb*(~holes)[..., None]).reshape(*blocks, 3).mean((1, 3))/weight[..., None]
        low = (glow*(~holes)).reshape(blocks).mean((1, 3))/weight
        if step > 1:
            # A small unsharp mask with wraparound. Skip transparent neighbours.
            detail = sum((col-np.roll(col, shift, axis)) *
                         np.roll(coverage, shift, axis)[..., None]
                         for shift in (-1, 1) for axis in (0, 1))
            col = col + .055*detail
        floors = np.abs(low[..., None]-LEVELS).argmin(2)
        cut = coverage == 0
        if step > 1 and holes.any():
            # Retain the original proportion of solid texels. Break equal-area
            # ties across the tile instead of favouring rows near the top.
            count = max(1, round(coverage.sum()))
            y, x = np.indices(coverage.shape)
            scores = coverage + ((x*37 + y*53) % 101)*.00001
            cut[:] = True
            cut.flat[np.argsort(scores.ravel())[-count:]] = False
        yield np.clip(np.rint(col), 0, 255).astype('B'), floors, cut


# Cut each least-light class independently, otherwise two identical greens
# (one glass, one mineral) can acquire each other's emission in the dark.
def pack(name, rgb, glow, holes, shared=None):
    size = len(rgb)
    if size not in (64, 128) or rgb.shape != (size, size, 3) or holes.all():
        raise ValueError(f'{name} needs a visible 64 or 128 square RGB painting, got {rgb.shape}')
    if not np.isin(glow, LEVELS).all():
        raise ValueError(f'{name} has least lights {np.unique(glow)}, expected {LEVELS}')
    levels = list(copies(rgb, glow, holes))
    colours = np.concatenate([a.reshape(-1, 3) for a, _, _ in levels])
    light = np.concatenate([l.ravel() for _, l, _ in levels])
    visible = ~np.concatenate([h.ravel() for _, _, h in levels])
    palette = np.zeros((256, 4), dtype=np.int32)
    indices = np.zeros(len(light), dtype='B')
    # Forty inks per picture at most. Each rare light class gets at least
    # four. Give a wholly luminous material the full ordinary tonal range.
    counts = np.bincount(light[visible], minlength=len(LEVELS))
    budget = np.zeros_like(counts)
    active = np.flatnonzero(counts)
    budget[active] = 4
    weights = np.sqrt(counts)
    for _ in range(40-4*len(active)):
        i = np.argmax(weights/(budget+1))
        budget[i] += 1
    cursor = 1
    for i, least in enumerate(LEVELS):
        take = (light == i) & visible
        if not take.any():
            continue
        n = min(int(budget[i]), 32)
        samples = colours[take]
        # Give scarce, saturated drawing pigments a vote beside the much
        # larger neutral ground. Only the original samples go into the mips.
        if name.startswith('chalk_') and name[6:].isdigit():
            bright = samples[np.ptp(samples, axis=1) > 64]
            samples = np.concatenate([samples, np.tile(bright, (6, 1))])
        swatch = Image.fromarray(samples[:, None, :]).quantize(n, palette=shared, dither=Image.Dither.NONE)
        inks = np.reshape(swatch.getpalette(), (-1, 3))
        count = len(inks)
        palette[cursor:cursor+count, :3] = np.rint(inks*31/255)
        palette[cursor:cursor+count, 3] = least
        indices[take] = np.asarray(swatch).ravel()[:take.sum()]+cursor
        cursor += count
    r, g, b, l = palette.T
    words = (r << 1) | (g << 11) | (b << 21) | (l << 6) | (l << 16) | (l << 26)
    data = (words.astype('<u4').tobytes()+indices[:1280].tobytes()).ljust(PAGE, b'\0')
    data += indices[1280:].tobytes()
    pixels = palette[indices[-size*size:]].reshape(size, size, 4)
    mean = np.rint(pixels[~holes, :3].mean(0)*255/31).astype(int).tolist()
    return data, pixels, mean


# Publish a completed file in one rename so concurrent builders see a whole version.
def publish(path, data):
    if path.exists() and path.read_bytes() == data:
        return
    path.parent.mkdir(parents=True, exist_ok=True)
    tmp = path.with_suffix(path.suffix+'.new')
    tmp.write_bytes(data)
    tmp.replace(path)


# Emit the directory, dedicated pages, C identifiers and builder metadata together.
def build():
    preview, table = {}, {}
    for group in GROUPS:
        paintings = group.paintings()
        shared = None
        if group is dawn:
            paintings = list(paintings)
            shared = dawn.swatches(paintings)
        for name, rgb, glow, holes in paintings:
            if name in table:
                raise ValueError(f'Duplicate picture name {name} in {group.__name__}')
            data, pixels, mean = pack(name, rgb, glow, holes, shared)
            table[name] = dict(size=len(rgb), mean=mean)
            preview[name] = (data, pixels, int(holes.any()))
    names = b''.join(n.encode()+b'\0' for n in table)
    name_at = 16+32*len(table)
    offset = (name_at+len(names)+PAGE-1)//PAGE*PAGE
    directory = bytearray(struct.pack('<4I', MAGIC, 1, len(table), 0))
    header = '/* Generated by tools/pictures.py. The index is permanent. */\n#ifndef PICTURES_H\n#define PICTURES_H\n'
    for i, (name, (data, pixels, holes)) in enumerate(preview.items()):
        r, g, b = table[name]['mean']
        directory += struct.pack('<8I', name_at, len(pixels).bit_length()-1, holes,
                                 r | g << 8 | b << 16, offset, 0, 0, 0)
        offset += len(data)
        name_at += len(name)+1
        header += f'#define PIC_{name.upper()} {i}\n'
    directory += names
    directory += bytes(-len(directory) % PAGE)
    output = directory+b''.join(d for d, _, _ in preview.values())
    publish(ROOT/'data/pictures.tex', output)
    publish(ROOT/'pictures.h', (header+'#endif\n').encode())
    publish(ART/'table.json', ('{\n'+',\n'.join(
        f'  "{n}": {json.dumps(t)}' for n, t in table.items())+'\n}\n').encode())
    return {n: p for n, (_, p, _) in preview.items()}


# Use the same integer tone curve and opposing four-place dither thresholds
# as draw_tables in draw.c. The proof sets the ambient dark colour to black.
def light(p, illumination):
    y, x = np.indices(p.shape[:2])
    order = np.array([[0,2,1,3], [3,1,2,0], [2,0,3,1], [1,3,0,2]])
    place = np.array([2,10,6,14])[order[y%4, x%4, None]]
    tone = np.array([0,35,57,77,94,111,126,141,155,169,183,195,208,220,233,244,
                     256,267,279,290,301,311,322,332,343,353,363,373,383,393,403,412])
    # span.c combines the palette bits and sampled light by OR.
    net = np.rint(np.asarray(illumination)*16).astype(int)
    lux = np.clip((net+15-place)//16, 0, 31) | p[..., 3:]
    full = p[..., :3]*tone[lux]*15//31
    lit = (full + place*16) >> 8
    return Image.fromarray((np.minimum(lit, 15)*17).astype('B'))


# Intersect a pinhole view with two adjacent walls, a floor and a ceiling.
def corner(pics, room):
    y, x = np.indices((240, 320))
    u, v = (x-160)/190, (y-120.5)/190
    depth = np.minimum(4/(1+abs(u)), 1.5/abs(v))
    s, t = (1+u)*depth, (1-u)*depth
    z = 1.5 + depth*v
    surface = np.where(z < .001, 2, np.where(z > 2.999, 1, 0))
    surface[(surface == 0) & ((z < .24) | (z > 2.78) | (abs(t-s) < .32))] = 3
    p = np.empty((*s.shape, 4), dtype=int)
    for i, name in enumerate(room):
        a = pics[name]
        wall = i in (0, 3)
        col = np.floor((s-t if wall else s)*64).astype(int)
        row = np.floor((z if wall else t)*64).astype(int)
        mask = surface == i
        p[mask] = a[row[mask]%len(a), col[mask]%len(a)]
    d = (s-2)**2+(t-3.7)**2+(z-1.6)**2
    return light(p, np.array([2, 4, 6])+np.array([34, 22, 8])/(1+d[..., None]*.55))


# Show two repeats each way under neutral, warm and cool light, then a room study.
def sheet(pics, path, names):
    selected = names or list(pics)
    rooms = [r for r in ROOMS if set(r).intersection(selected)] or ROOMS[:1]
    page = Image.new('RGB', (1128, max(len(selected), len(rooms))*278), '#18171e')
    for i, name in enumerate(selected):
        if name not in pics:
            raise ValueError(f'Unknown sheet picture {name!r}. See tools/pictures/table.json')
        ImageDraw.Draw(page).text((8, i*278+3), name, fill='white')
        p = np.tile(pics[name], (2, 2, 1))
        y, x = np.indices(p.shape[:2])/len(p)
        lamp = 1/(1+1.6*((x-.42)**2+(y-.84)**2))
        for j, lux in enumerate((16, 2+lamp[..., None]*[30, 20, 10], [3, 5.2, 9])):
            im = light(p, lux).resize((256, 256), Image.Resampling.NEAREST)
            page.paste(im, (8+j*264, i*278+18))
    for i, room in enumerate(rooms):
        page.paste(corner(pics, room), (800, 18+i*278))
    page.save(path)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--sheet', type=Path)
    parser.add_argument('names', nargs='*')
    args = parser.parse_args()
    paintings = build()
    if args.sheet:
        sheet(paintings, args.sheet, [n for a in args.names for n in a.split(',')])
