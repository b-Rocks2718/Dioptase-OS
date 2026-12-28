# Make a region

Work in `root/skyforge2/tools/world`, with a Python that has NumPy and Pillow, and in a
folder of your own. These commands leave the installed game alone.

```sh
make -C ../.. build/host/view
D="$PWD/../../build/my-region"
mkdir -p "$D/data"
ln -sf "$PWD/../../data/grain.dat" "$D/data/grain.dat"
export PYTHONDONTWRITEBYTECODE=1 OMP_NUM_THREADS=3 OPENBLAS_NUM_THREADS=1
python compile.py harbour --check --out "$D/data/land.dat"
python look.py "$D/plan.png" --bounds 3450 3100 5150 5050 --grid 200
../../build/host/view -root "$D" "$D/eye.png" 4850 3830 243 162 -26 0 -20 42
```

## What goes into the game

The default build places the colony on the assembled survey. [camps.py](camps.py)
grades roads and runways, then puts both the patrols and their waypoints in the
land file. Keep each route number local to one camp. Speeds are metres per second.
A negative speed closes the loop. `camp_open` deploys a whole formation, while
`camp_call` takes one member by kind and zero-based file order.

[colony.py](colony.py) paints the broad woods and terraces, converts the northern
materials and cuts the lava outlet. Dressings run after the region blend and
before the metre pictures contribute their rise. A stamp placed on a sill can
block a flood. After changing either pass, run the checked build above and
`python test_world.py`. The checks cover the crater lip, material
conversion, rail formation and both branches of each waterway.

## Add a layer

Copy this example into `regions/NAME.py` using a lowercase name, change the bounds and run
`compile.py NAME`. The last four coordinates in each box are west, south, east, north in metres.
The north and east limits are exclusive. Write a docstring on the file and on `build`.

```python
"""A pale hill on the flats."""
from stamps import *
BOUNDS = (2800, 1600, 3800, 2600)
FEATHER = 64

def build(w):
    """Let a shell bank rise out of the wet sand."""
    shape = w.bump(3300, 2100, 220)
    w.height += 38 * shape
    w.paint(shape > .3, SHELLS)
```

- World 0..8192 m, east +x, north +y, up +z. The morning sea stands at 200. `w.height` and `w.water` are ground and **depth** in metres, `w.cover` is a byte. Arrays use `[row, column]` with south first. `w.x` and `w.y` are broadcast coordinates of 4 m cell centres. Use `w.z(x,y)`, `w.at(x,y)`, `w.distance(x,y)`. `p = w.around(x,y,r)` and `p = w.window(*bounds)` are clipped views. Write through with `p.height[:] = ...`.
- Each layer sees the same `base.py`. Changed samples blend back in alphabetical order, fading over FEATHER metres at internal edges. Stamps and things stay whole. `base.finish` supplies missing villages, landmarks and inlets. Use your region number for the village. Flag 0 is the start. Village defaults use 8 + region. Keep other flag numbers unique. The springs are already in the base.
- `w.thing(THING_LAMP,x,y,colour,size,z=0,yaw=90)` takes p0..p5 in [thing.h](../../thing.h) order. Heights are offsets unless `flags=THING_ABSOLUTE`. Degrees turn left from east. Use `w.place('NAME',REGION_FLATS,x,y,reach,size)` where size 2 is a region.
- `put(w,house(kind,size),x,y,turn=0)` places a picture by centre. **Only put** takes quarter turns. Default footing is level at its centre. Use `level=False` for a picture following the ground. `village(w,x,y,kind,houses,seed,number=2,flag=10)` returns the sites it found, with a square, lanes, a flag and an open field. Supply a fairly flat dry 400 m square. Kinds 0..7, sizes 0..3.
- `look.py OUT.png` assembles the source layers. Add `--heights`, `--bare` or `--size 1200`. The viewer reads the packed file. Its arguments after the output are x, y, metres above the surface, yaw, pitch, roll, sun yaw and sun elevation. `look.py OUT.png --line x0 y0 x1 y1 --count 6 --above 125` samples the installed game.
- Omit `--out` to replace the shared `data/land.dat`. `--check` runs the game's C loader against every map cell before installation. `--fresh` rebuilds all layers, useful after changing imported helpers. The cache is in `build/world`, or in `world` under `SKYFORGE_WORK`. A fresh checked build takes about five seconds, a cached one two.

## Brush index

![A catalogue of the terrain brushes](brushes.png)

[terrain.py](terrain.py) has the signatures. Fields return arrays to add or mix, for example
`w.height += 45*dunes(w, spacing=300, wind=80, seed=3)`. Wind points **downwind**.
`terraces(w.height, 12)` returns a stepped map. Other brushes change the land in place.
Use `plateau`, `dam`, `w.flat(points,height)` for absolute elevations. Towers, blocks,
cones, drips and depressions use amounts relative to the ground. `foot` points north before turning.

For water, try `channel(w, points, 320, 265, width=24, bank=32)`. Leave enough fall, ideally
1 m in 40. `w.falls(points, surface=True)` reports uphill barriers as (x,y,rise).
`w.drain(x,y)` stops at the first level or uphill step. `w.lake(x,y,level)` floods the connected
bed and returns its mask. A broken rim can fill the whole window. Shape the ground **first**,
since changing it later leaves the old depths in place. Check `ways.py` for the ten routes.
Tiny rises of 1–3 height units occur where a diagonal crosses the grid.

![A catalogue of metre pictures](roofs.png)

[stamps.py](stamps.py) draws roofs and objects. Try `put(w,shell(1,60),x,y,2)` or
`write(w,'EAST',x,y,20,15,INK,hand='large')`. For new art, make `Picture(width,depth)`
up to 128 m each way and use `.ink(mask,height,colour,wall,shade)` or `.rect(...)`.
Heights are 0..63.5 m. Colour and shade are indices into PALETTE. A higher stamp wins at
each metre, equal heights go to the later one in file order. The 4 m terrain includes
the mean rise. Check for unintended dams.

Keep a stream clear when placing rocks along a bank. For example,
`stones(w, x, y, 80, 15, avoid=line)` leaves a trench-wide strip along the polyline.

`test_world.py` checks lake edges, slope and
dam behaviour, layer overlap, all stamp rotations and the two routes from each spring.
`flow_check.py` runs the host water solver with ideal cuts. It takes longer than a build.
