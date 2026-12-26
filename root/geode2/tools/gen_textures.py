"""Build the TEX2 palette and column-major tiles from blocks.py.

Index zero is a hole (strength -1). Spare slots use the darkest solid ink. Shared faces (plate_side) stay passive even
on powered blocks. Far colour uses ordinary ink nearest the mean of visible texels. For a far glint use the most frequent shining ink, brighter on ties.
The sheet shows awakened crystals, with emissive ink as a floor on lighting.
"""
import argparse
import struct
from pathlib import Path
import numpy as np
from PIL import Image, ImageDraw
import blocks
import lights
from pictures.paint import RGB, KINDS

from pictures import fluids, rind, crystal, island, underwood, sea, drift, works, hush, old, build, living

DATA = Path(__file__).resolve().parents[1]/"data"
GROUPS = {
    "water": ("sea",fluids), "rind_green": ("black",rind),
    "crystal_green": ("black",crystal), "grass_top": ("island",island),
    "loam": ("underwood",underwood), "chalk": ("sea",sea),
    "cloudstone_top": ("drift",drift), "iron": ("works",works),
    "nightglass": ("hush",hush), "old_brick": ("island",old),
    "planks": ("island",build), "=seed_top": ("works",living),
}
CRYSTALS = dict(zip("green blue white yellow violet red opal black".split(),
                    "underwood sea drift works hush red opal black".split()))

# Group boundaries follow the first occurrence of a face in the block list.
def pictures():
    for name in blocks.pictures():
        if name in GROUPS:
            world, module = GROUPS[name]
        n = 16 if name.startswith("=") else 32
        owners = [b for b in blocks.BLOCKS if name in (b.top,b.side,b.bottom)]
        hue = owners[0].glow
        kind = 0 if not hue else 1 if hue=="own" else 2+list(CRYSTALS).index(hue)
        if name == "=missing":
            yield name,world,np.full((n,n),nearest(np.zeros((1,3)))[0],dtype="u1")
            continue
        artist = works if name in ("=switch","=switch_on") else module
        rgb, strength = artist.draw(name.lstrip("="),n)
        if module in (rind, crystal):
            world = CRYSTALS.get(name.split("_")[-1],"black")
        if module==living:
            if name in ("=seed_top","=spring","=float","=ember","=spark_top","=bell0"):
                world = {"=seed_top":"underwood","=spring":"sea","=float":"drift",
                         "=ember":"red","=spark_top":"works","=bell0":"hush"}[name]
        if name=="lava":
            world = "red"
        assert rgb.shape==(n,n,3) and strength.shape==(n,n), name
        assert bool(kind)==bool((strength>0).any()), name
        yield name,world,encode(rgb,strength,kind)

# Only compare distinct paints to the palette, keeping searches small.
def nearest(colours, kind=0):
    pool = np.flatnonzero(KINDS[1:]==kind)+1
    d = colours[:,None,:]-RGB[pool]
    return pool[np.argmin((d*d).sum(axis=2),axis=1)]

# Each crystal has three dedicated intensities. Permanent lights share hues.
def encode(rgb,strength,kind):
    values, inv = np.unique(np.rint(rgb*15).reshape(-1,3),axis=0,return_inverse=True)
    out = nearest(values)[inv].reshape(strength.shape).astype('u1')
    out[strength<0] = 0
    lit = strength>0
    if kind>=2:
        out[lit] = np.flatnonzero(KINDS==kind)[0]+strength[lit]-1
    elif kind:
        target = rgb[lit]
        floor = np.array([0,.65,.87,1])[strength[lit]]
        out[lit] = nearest(15*target*np.maximum(1,floor/target.max(axis=1))[:,None],1)
    return out

# Include each quadrant in block row order, transposing within the quadrant.
def pack(items):
    offsets,count = blocks.tiles()
    tiles = []
    for name,_,face in items:
        assert offsets[name]==len(tiles)
        for y in range(0,len(face),16):
            for x in range(0,len(face),16):
                tiles.append(face[y:y+16,x:x+16].T)
    assert len(tiles)==count
    tiles = np.array(tiles)
    # Match the renderer's reduced tiles. Air contributes no pigment.
    visible = (tiles!=0).sum(axis=(1,2))
    assert visible.all(), "A completely transparent tile has no distant colour"
    means = nearest(RGB[tiles].sum(axis=(1,2))/visible[:,None]).astype('u1')
    far = bytearray()
    for tile in tiles:
        freq = np.bincount(tile.ravel(),minlength=256)*(KINDS!=0)
        far.append(int(np.argmax(freq*64+RGB.sum(axis=1))) if freq.any() else 0)
    return (struct.pack("<II",0x32584554,count)+(RGB@[1,16,256]).astype("<u2").tobytes()
            +KINDS.tobytes()+tiles.tobytes()+means.tobytes()+far)

# Preview decoded colours after light multiplication and display rounding.
def sheet(items,path):
    page = Image.new("RGB",(4*208,84*((len(items)+3)//4)),"#15131d")
    pen = ImageDraw.Draw(page)
    for i,(name,world,face) in enumerate(items):
        x,y = i%4*208,i//4*84
        pen.text((x+2,y),name,fill="#eadfcf")
        for j,light in enumerate((1,np.array(lights.HUES["warm"])/2,np.array(lights.WORLDS[world][1])/3)):
            pixels = RGB[face]*np.maximum(light,(KINDS[face]>0)[...,None])
            patch = Image.fromarray((np.rint(pixels)*17).astype("u1"))
            for a in range(2):
                for b in range(2):
                    page.paste(patch,(x+j*68+a*len(face),y+16+b*len(face)))
    page.save(path)

# Replace the pack in one step so concurrent readers always see whole tiles.
def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--sheet")
    args = parser.parse_args()
    assert list(lights.HUES)==blocks.HUES and RGB.shape==(256,3)
    items = list(pictures())
    path = DATA/"textures.dat"
    temp = path.with_suffix(".new")
    temp.write_bytes(pack(items))
    temp.replace(path)
    if args.sheet:
        sheet(items,args.sheet)

if __name__=="__main__":
    main()
