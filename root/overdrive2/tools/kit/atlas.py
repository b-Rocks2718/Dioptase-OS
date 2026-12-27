"""Ground for the paper map. Sample the same terrain as the verges, then
compare it to the actual water tiles so a pond can sit above sea level.
Roofs mark occupied ground without disclosing the course of unseen roads.
"""
import numpy as np
from PIL import Image, ImageDraw

from .world import FAR, OLD

WATER = {"sea", "river", "water_oil"}
SHORE = {"mud", "quay"}
ROOFS = {"block_roof", "roof_tile", "station_roof", "tank"}
CELL = 16
LIMIT = 512


def records(world):
    """Yield the optional map header and a row per latitude, starting south."""
    if not world.roads or (world.land is None and not (WATER | SHORE | ROOFS).intersection(world.tex)):
        return
    points = np.vstack([r.line.p[:,:2] for r in world.roads])
    # Cover the whole folded sheet, including the margins of a close
    # view centred at either end of a road. See the two scales in map.c.
    pad = max(r.width for r in world.roads)
    extent = np.ptp(points,axis=0)+2*pad
    full = max(extent / [268,182])
    paper = np.array([296,202])
    size = np.maximum(full*paper, extent+min(9,full)*paper)
    centre = (points.min(0)+points.max(0))*.5
    lo = np.maximum(-32768, np.floor((centre-size*.5)/CELL)*CELL).astype(int)
    span = centre+size*.5-lo
    step = max(CELL, int(np.ceil(span.max()/LIMIT)))
    width,height = np.ceil(span/step).astype(int)
    water = Image.new("F",(width,height),-np.inf)
    shore = Image.new("L",water.size)
    roofs = Image.new("L",water.size)
    lake,bank,town = map(ImageDraw.Draw,(water,shore,roofs))
    textures = list(world.tex)
    sea = -np.inf
    for group in world.faces.values():
        for tex,flags,layer,p,_ in group:
            if layer==FAR or flags & OLD:
                continue
            name = textures[tex]
            if name in WATER:
                draw,ink = lake,float(p[:,2].mean())
                if name=="sea":
                    sea = max(sea,ink)
            elif name in SHORE:
                draw,ink = bank,2
            elif name in ROOFS or name.startswith("container_"):
                draw,ink = town,7
            else:
                continue
            # A small cottage should still leave at least one dot of ink.
            draw.polygon(np.floor((p[:,:2]-lo)/step).ravel().tolist(),fill=ink)

    grid = np.zeros((height,width),dtype=np.uint8)
    # The sea extends past the last rendered tile. Rivers and ponds do not.
    level = np.maximum(np.asarray(water),sea)
    wet = np.isfinite(level)
    if world.land is not None:
        x,y = np.meshgrid(lo[0]+(np.arange(width)+.5)*step,lo[1]+(np.arange(height)+.5)*step)
        z = world.land.height(x,y)
        wet &= z <= level
        # Use a wider contour interval in the mountains. Keep the low
        # interval in a flat basin large enough to absorb verge noise.
        interval = max(6,np.percentile(z,95)/4)
        grid[:] = 3 + np.digitize(z,[interval,2*interval,3*interval])
        # Only tint banks where land adjoins water. The paper outside
        # the region and the deep water between islands stay unmarked.
        neighbours = np.pad(wet,1)
        edge = (neighbours[:-2,1:-1] | neighbours[2:,1:-1] |
                neighbours[1:-1,:-2] | neighbours[1:-1,2:])
        grid[edge] = 2
    grid[wet] = 1
    grid[np.asarray(shore)>0] = 2
    grid[np.asarray(roofs)>0] = 7
    yield f"map {width} {height} {step} {lo[0]} {lo[1]}"
    for row in grid:
        yield "cells " + (row+ord("0")).tobytes().decode("ascii")
