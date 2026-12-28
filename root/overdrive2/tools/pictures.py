"""Build the OVERDRIVE 2 picture file and inspect its indexed, page-aligned data.
Only the catalogue order assigns numbers. The sheet uses the packed colours,
including the light floors, so it also tests the result of palette reduction.
"""
import argparse
import json
from pathlib import Path
import struct

import numpy as np
from PIL import Image, ImageDraw

from pictures import road, beside, coast, city, neon, rings, surfaces, welcome, harbour, flats, peaks, tide, ring, distance, grandstand, tracks_noon, tracks_neon, tracks_noon_2, tracks_neon_2, tracks_north, tracks_port, tracks_salt, tracks_salt_2, tracks_rain, tracks_snow, tracks_mile, tracks_cable, tracks_ice, tracks_hotel, tracks_pipes, tracks_tide, tracks_storm, tracks_signs

ROOT = Path(__file__).resolve().parents[1]
ART = ROOT/'tools/pictures'
GROUPS = [module.paintings for module in
          (road, beside, coast, city, neon, rings, surfaces, welcome, harbour,
           flats, peaks, tide, ring, distance, grandstand)]
GROUPS.append(harbour.ports)
GROUPS.append(welcome.left_board)
GROUPS.append(welcome.turns)
GROUPS.append(tracks_noon.paintings)
GROUPS.append(tracks_neon.paintings)
GROUPS.append(tracks_noon_2.paintings)
GROUPS.append(tracks_neon_2.paintings)
GROUPS.append(tracks_north.paintings)
GROUPS.append(tracks_port.paintings)
GROUPS.append(tracks_salt.paintings)
GROUPS.append(tracks_salt_2.paintings)
GROUPS.append(tracks_rain.paintings)
GROUPS.append(tracks_snow.paintings)
GROUPS.append(tracks_mile.paintings)
GROUPS.append(tracks_cable.paintings)
GROUPS.append(tracks_ice.paintings)
GROUPS.append(tracks_hotel.paintings)
GROUPS.append(tracks_pipes.paintings)
GROUPS.append(tracks_tide.paintings)
GROUPS.append(tracks_storm.paintings)
GROUPS.append(tracks_signs.paintings)
PAGE = 4096
MAGIC = 0x58455444
LEVELS = (0, 8, 12, 16, 20, 24, 28, 31)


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
def pack(name, rgb, glow, holes):
    size = len(rgb)
    if size not in (64, 128) or rgb.shape != (size, size, 3) or holes.all():
        raise ValueError(f'{name} needs a visible 64 or 128 square RGB painting, got {rgb.shape}')
    if not np.isin(glow, LEVELS).all():
        raise ValueError(f'{name} has least lights {np.unique(glow)}, expected {LEVELS}')
    levels = list(copies(rgb, glow, holes))
    if name == "city_below":
        # Most streets are narrower than a sample. Let the brightest
        # junction tint its block, keeping the dark districts between.
        for col, _, _ in levels[:-1]:
            n = len(col)
            block = rgb.reshape(n, size//n, n, size//n, 3)
            peak = block.max((1, 3)).astype(float)
            col[:] = np.maximum(col, peak*np.maximum(0, peak.max(2, keepdims=True)-140)/195)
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
        swatch = Image.fromarray(samples[:, None, :]).quantize(n, dither=Image.Dither.NONE)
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
    for catalogue in GROUPS:
        for name, rgb, glow, holes in catalogue():
            if name in table:
                raise ValueError(f'Duplicate picture name {name} in {catalogue.__module__}')
            data, pixels, mean = pack(name, rgb, glow, holes)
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


# Render the packed palette with the Bayer thresholds and shade table from
# span.c. Illumination is expressed in shade steps, with 16 at full exposure.
def light(p, illumination):
    y, x = np.indices(p.shape[:2])
    order = np.array([[0,8,2,10], [12,4,14,6], [3,11,1,9], [15,7,13,5]])
    grain = order[y%4, x%4, None]
    tone = np.array([0,35,57,77,94,111,126,141,155,169,183,195,208,220,233,244,
                     256,267,279,290,301,311,322,332,343,353,363,373,383,393,403,412])
    # span.c combines the palette bits and sampled light by OR.
    net = np.rint(np.asarray(illumination)*16).astype(int)
    lux = np.clip((net+grain)//16, 0, 31) | p[..., 3:]
    full = p[..., :3]*tone[lux]*15//31
    lit = (full + 32+(3-grain//4)*64) >> 8
    return Image.fromarray((np.minimum(lit, 15)*17).astype('B'))


# Show two repeats each way under neutral, warm and cool light. Areas
# cut out for sky or windows have the dark ground of the proof sheet.
def sheet(pics, path, names):
    selected = names or list(pics)
    page = Image.new('RGB', (800, len(selected)*278), '#18171e')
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
    page.save(path)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--sheet', type=Path)
    parser.add_argument('names', nargs='*')
    args = parser.parse_args()
    paintings = build()
    if args.sheet:
        sheet(paintings, args.sheet, [n for a in args.names for n in a.split(',')])
