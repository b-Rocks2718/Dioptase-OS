# GEODE 2 world kit

For a first build, a camera view and a walk through the result, see
[the tools guide](../README.md).

Start from a sightline you can test. In [the sampler](../worlds/sampler.py),
stand at (85.5, 35, 120.5) facing east. The bridge, arcade and far arch line up.
The floor under the bridge is another route. Check both directions before adding
trees or dropping masonry on the road.

## 1 · Cut the room, then furnish it

Run from the game directory with the tools venv (Python, NumPy and Pillow).

```sh
nice -n 15 python tools/build_world.py sampler --maps "$W/survey" --check
nice -n 15 python -m unittest discover -s tools
```

Set `W` to your scratch directory. The builder imports `tools/worlds/NAME.py`,
calls `build()`, writes `data/NAME.geo` and updates `worlds.h`. For a new name,
append it once to `WORLDS` in [marks.py](marks.py). Keep existing indices stable.
Here is a small module you can also run with `PYTHONPATH=tools`.

```python
"""A gently rising grove with a door on the east bank."""
import numpy as np
import worldkit as k

def build():
    """Leave the central walk free of roots."""
    w = k.World("underwood", seed=13)
    floor = k.smooth_floor(k.heightmap(32, 5, scale=42, octaves=3, seed=w.seed))
    rock = k.strata((.08, -.04), [("mudstone", 6), ("slate", 2)])
    k.cavern(w, floor=floor, material=rock)
    faces = k.top_faces(w) & (w.type == k.block("mudstone"))
    k.paint(w, faces, "moss", depth=1)
    k.scatter(w, faces & (k.Z > 138), .02, 12,
              lambda x, y, z: k.mushroom(w, (x, y, z), "pale", 12))
    k.gateway(w, (145, 32, 114), (145, 32, 126), height=11)
    w.region[:] = 1 + np.arange(240)[:, None] // 80
    w.mark("start", 100.5, int(floor[100, 120])+1, 120.5, yaw=0)
    w.mark("lamp", 125.5, int(floor[125, 120])+1, 120.5, number=1)
    k.seal(w)
    return w
```

**Points are x, y, z. Arrays are x, z, y.** East, up, south. A block index
specifies the occupied cube. Its centre in game space is half a block farther
on each axis. Put feet one above a solid floor. A mark's yaw is degrees from
east toward south. `w.type` is uint8 (240,240,128), `w.region` uint8 (240,240).
Use `k.X, k.Z, k.Y` for broadcast masks. Raw NumPy indices wrap at negative
values. Shapes and `k.brick` clip instead. Box corners are inclusive.

- **Fields.** `k.noise(x,z,scale=24,seed=3,octaves=3,ridged=True)` also takes
  x,y,z. `k.domain(x,z,strength=8)` supplies distorted coordinates.
  `distance, ids = k.worley(x,z)` returns distances in cell units and site
  hashes. Use `k.curve_distance([(10,20),(70,40)],x,z)` for a path. A material
  is a block name, number or function of three selected index vectors returning
  integer IDs. Try `k.surface_material(floor)` for soil, rock and slope.
- **Solids.** `w.fill(k.ellipsoid((88,40,80),(10,14,9)), "slate")`,
  `w.carve(k.tube([(70,39,80),(85,41,76),(94,39,81)], 4, 2))`.
  [Shapes](shapes.py) include box, slab, cone, cylinder, torus, capsule,
  prism and wedge. Combine with union, smooth_union, intersect, subtract,
  shell or warp. Use `.mask()` only when you need the full array. Raw boolean
  masks and numeric fields (inside at ≤ 0) work too. Tapers and ellipsoids
  approximate distance away from the surface.
- **Rock.** `k.cavern(w, floor=None, bottom=False)` opens the deep.
  `k.seal(w, bottom=False)` restores three shell blocks on sides and roof.
  See [terrain.py](terrain.py) for cluster, dripstone, terrace, ledge,
  chimney, rooms and gallery. Gallery points are feet. Carve through rock,
  leaving support beneath and at least one horizontal block per rise.
  Top, wall and ceiling face masks select the solid side. Paint grows inward
  one face neighbour per layer. Keep `erode` away from thin floors.
- **Construction.** `k.tower(w,(168,34,97),height=29,radius=8)` includes
  a south door and climbable hatch. [Things](things.py) also has pillar,
  arch, wall, gateway, colonnade, house, sagging bridge, stairs, ladder,
  root, tree, mushroom, vein, boulder and rubble. Give stairs axis-aligned
  waypoints at tread height. Use `ruin=.4` for broken masonry. After cutting
  through a town, `k.collapse(w,(134,34,90),(202,72,151))` drops disconnected
  old stone. Include the foundation in the lowest layer. For small repeats,
  `k.stamp(w,(51,35,41),[["xx"," x"],[" x","  "]],{"x":"brass"},turn=1)`
  stacks text layers bottom first, mirroring before clockwise quarter turns.

## 2 · Water, marks and proof of a route

A lake floods sideways, down and back up to the inclusive water level. Supply
an air seed below the rim. Touching the specified x,z rectangle or bottom is
a leak. The first escape is returned and the canvas stays intact.

```python
import worldkit as k
w = k.World("basin")
k.brick(w, (30, 16, 30), (72, 30, 72), "slate")
k.brick(w, (33, 20, 33), (69, 30, 69), "air")
assert k.lake(w, (45, 21, 45), level=27, bounds=(30,30,72,72)) is None
k.waterfall(w, (40, 41, 44), bottom=27)
w.mark("zone", 41, 28, 45, kind="wind", size=8)
```

`k.river(w,[(96,57,38),(84,55,44),(72,53,47)],width=5)` cuts a bed
through existing banks. Keep the water levels nonincreasing. Trim rounded
ends at a waterfall lip. The rules leave finite authored pools unspecified.
`k.settle(w)` drops loose water, then treats pools and springs as sources,
spreading seven cardinal steps per supported landing. It preserves painted
fall curtains. Repeating it after removing a spring dries its generated flow.
This distinction lives on the canvas only. Inspect exposed flow edges.

**Marks.** The first argument is positional so `kind=` can describe a creature
or zone. `w.mark("lamp",40.5,31,50.5,number=2,next=3,next2=5)` returns its
zero-based record index. Number lamps from one so unused links can be zero.
Only planted seeds take a mark, e.g. `w.mark("seed",54,57,189,dir=0)`.
The directions 0 through 5 are +x, -x, +z, -z, up and down. Leave loose seeds
unmarked. Region zero belongs to the heart, and 1 through 3 to the suns.
See `KINDS` in [marks.py](marks.py) for the ordered slots. The kit assigns
indices in table order. Parameters and flags are unsigned half words, default
zero except count one. Creature IDs, prop turn/scale units and spawner timing
remain game-defined. `world="island"` on exit and `model="glowcaps"` on prop
resolve against WORLDS and the generated models header. Rebuild after changing
model indices. A GEO2 header is 64 little-endian bytes, then column runs,
region runs and up to 1,024 forty-byte marks without inter-section padding.
Readers must allow a mark stream starting between word boundaries.

**Checks.** `g = w.check()` prints mark routes, estimates for direct two-high
excavations, straight-line lamp distances, loose blocks, wet edges, region
coverage, nonzero counts and worst columns. The brief asks for warnings over
seven runs. The renderer stores eight opaque runs and eight see-through runs
per column. The check counts these separately from collision runs.
`k.routes(w)` gives the graph without printing. Test `g.at(168,64,97)` and
inspect `g.positions[g.reachable & ~g.returns]` for one-way drops. Centred
foot cells require two free blocks and allow a single step, a jump of up to
four, climbing beside flagged solids, swimming and safe drops. The clearance
test approximates jump arcs. It excludes running, dynamic blocks and digging.
A ceiling sun is normally unreachable on foot. Excavation samples nearby
axis-aligned approaches. A longer or winding route may cost less.

**Survey.** `w.maps(directory, sections=[((0,120),(239,120)),((71,0),(71,239))])`
draws a single PNG. Each letter identifies the starting end of the cut.
Plans tint material by height and use the largest air gap in each column.
A canopy can hide the walk below. Cut across it before moving the path.

The sampler takes about two seconds here including maps and checks. Fast
operations use local bounds or 2D fields. Full-volume 3D noise, especially
Worley, long sweeping tubes, very dense scatter callbacks and very large
floods cost most. Clip to the working area. Recheck after changing a random
draw upstream of a ruin or grove, since it can move debris onto a lamp.

For open sky the Island survey replaces the ceiling with the bottom of the sea.
Use `w.maps(directory, waterline=44)` in a flooded hollow to show the highest
solid surface below that level in the second panel. Keep a second copy of the
ordinary ceiling sheet. The survey reports lateral banks exposed to air.
Standing sea water never falls. The game computes spring flow, so place the
source alone and leave its course dry. The optional `settle` operation above
is for sculpting loose drops and streams on a separate canvas.

**Circuits.** `from worldkit.circuit import Circuit` then `c = Circuit(w)`.
Edit the private copy with `c.put((175,35,113),"wire")`, add a post number
to `c.lit`, and call `c.step((171,36,115),light=True)` once per tenth of a
second. It returns the Works contacts currently carrying current (41–43).
The fifteen inverters under the deck give one stroke every thirty ticks.
The head retracts on the next tick. Use `c.toggle((173,36,113))` to hold
the ram while the clock runs underneath. Inspect `c.on`, `c.open`,
and `c.events` after each tick. `k.routes(c.snapshot())` sees the current
blocks with open gates removed. This is a geometry export. It keeps the
original marks and does not save tick state or a clerk's current position.

Wires and gate leaves propagate through face neighbours in the same tick.
Inverters and eyes read the previous tick. A mover extends on the rising
edge and retracts on the falling edge. Drills need ten powered ticks. Supply
the current stream cells in `c.flow` and call `c.advance()` for each clerk
stride. Speeds, player reach, fluid spread, sun latching and the counter
display belong to the game. Fan, blast and bell effects are events only.
Run `python -m unittest worldkit.test_works` with tools on PYTHONPATH to
exercise both repairs and alternate circuits on the actual map.

The reference uses the builder rules for eyes (cell distances of 5, 6
and 8), a wire under each inverter, and powered fans. On the host, eyes
sample the light field and player eye height, unwired fans can run freely,
and the drill checks the global one-second beat. Start a cold inverter
with one tick to latch the input before expecting current on its output.
For comparisons, measure a whole cycle and use the game to test an actual
placement or interaction. The route checker only tests the resulting floor.

With the host player built, try
`play -root . -save DIR -pics DIR -world works tools/worldkit/foundry.play`
from the game directory. Use an empty scratch directory for DIR. The script
starts on the loading platform with two wires and four stones. It brakes,
repairs and reloads the rail, walks out and connects the socket. Look for
`aiming at wire_on` at the end. The fourth stone fills the loading gap for
the footpath finder, which cannot jump.
