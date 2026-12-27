# Building a region

Work from the game directory with Python 3, NumPy, Pillow and a C++17 compiler.
Put one function called `build(r)` in `tools/regions/NAME.py`. Try this as
`tools/regions/court.py`.

```python
def build(r):
    with r.zone("Court"):
        r.room((-5, -6, 0), (5, 5, 7), skirting=0)
        r.row((-3, -3, 0), (-3, 3, 0), 3, 7, radius=.32, sides=6)
        r.thing("start", (0, -4, 0), 90, name="Entry")
        r.lamp((-1, -1, 3), (1.4, .86, .4), 9)
    r.doorway((0, 5.5, 0), 3, 4, 1, "Gate", shape="round")
    with r.palette("mine"), r.zone("Heading"):
        r.tunnel([(0, 6, 0), (0, 14, 0)], 4, 4, "mine")
        r.rails([(0, 7, 0), (0, 13, 0)])
        r.lamp((1, 10, 2.5), (.42, .8, 1.5), 8, name="Blue", style="own")
    r.storeys = {"ground": 1}
    r.sections = {"length": ("x", 0)}
```

```sh
python tools/build_region.py court -fast -map build/cuts -look 0 -4 1.6 90 0 build/front.ppm
python tools/build_region.py court -threads 3
python tools/build_region.py sampler -map build/sampler -look 0 49 -4.35 90 4 build/lake.ppm
```

The driver builds the compiler as needed, saves the text in
`build/host/NAME.txt` and installs `data/NAME.rgn`. Repeat `-look` for several
320 × 240 reference views. Its arguments are eye x, y, z, yaw, pitch and file.
Use `-fast` to work with direct light and a single shadow ray. Omit it to
bake soft shadows and two bounces. Check the result in the game too.

## Lay out the spaces

Use metres. East is +x, north +y and up +z. Yaw 0 looks east, 90 north.
Keep everything inside ±125 m, allowing rock behind walls. Coordinates on
a 1/64 m grid work well. Features thinner than 1/256 m may vanish.

Start with solid rock. `box(lo, hi)`, `prism(plan, bottom, top)` and
`hull(points)` remove it. Use `op="add"` to put rock back or `op="water"`
to flood a volume. Later operations win. Plans must be convex and hulls
work best with a handful of points. A room adds skirting and cornice as
separate pieces. Leave them out at crossings where they would obstruct a
door. A tunnel takes a path of floor centres and a section of `flat`,
`mine`, `pointed` or `round`. Give caves a path of floor centres too.
Start with the default nine points per hollow and 1 m light spacing. The
more cuts through irregular rock, the more faces the game has to draw.

`with r.at((x,y,z), yaw):` translates and turns everything in the block,
including texture axes. Doorways and arches are centred at the sill, with
+x across and +y through. Leave a gap between rooms equal to the doorway
depth. The portal in its middle must close the **whole** opening, including
any way around or above. Use `r.portal(points, name, door)` for a custom
opening. `door` is a game number or -1. A portal creates a visibility
boundary. The door leaf itself needs a moving piece.

`with r.zone("Hall"):` labels the next hollow's centre. Supply a second
argument for an explicit point in open space if that centre will be filled
in later. Labels never force a split. Read the compiler's counts to see how
many rooms really resulted. Aim for about 250 world and 250 piece faces in
view. A turn between portals stops a long view through several expensive rooms.

## Build, light and check

Use `r.block(lo, hi, mat)` for a fixed detail. Group several bodies with
`with r.piece("Leaf", (0,5,0), moves=True):`. Inside it, ordinary shapes
add solids. The pivot does not translate them. Pieces clip to the open
space, never carve the walls and belong to a single zone. Do not span a
portal with a large piece. `r.poly(points, mat, flags)` paints a clockwise
sheet without collision. Import `BOTH`, `CLEAR`, `ADD`, `GLOW`, `SKY`,
`WATER` and `FLOW` from `kit`. OR the flags together.

If a moving piece comes up through a flat floor, give `r.piece` the
floor height in local metres, for example `moves=True, rise_from=-6`.
This keeps the entire skin even where buried at rest. Its buried rows
sample light just above the floor. Keep the piece within its own zone
throughout the movement. Collision still comes from the same solids.

For a large piece often seen from one spot, `near_first=(x,y,z)`
in local metres orders the finished faces by nearest corner to that
eye point. The order stays fixed as the piece moves. Water and additive
sheets keep their order. Avoid this hint on coincident opaque surfaces
where the drawing order decides the winner.

Use a picture name from `tools/pictures/table.json`, or a role such as
`wall`, `floor`, `ceiling`, `trim`, `shaft`, `metal` or `beam`.
A material dictionary such as `{"floor": "floor_mosaic"}` replaces just
that role. Choose `town`, `mine`, `halls` (default), `sea`, `wood`,
`house` or `small` with `r.palette`. Set `density=64` in texels per
metre, `offset=(u,v)` in texels and `along=(x,y,z)` for a preferred
horizontal picture axis. A beam can take `fit=True`. At standard density,
`lux` accepts .125, .25, .5 or 1 metre. The compiler cuts large surfaces
at light grid lines to keep each net within 33 × 33 samples.

`r.lamp(at, colour, radius)` takes linear RGB. A unit lamp gives about
1.3 at two metres with an eight-metre radius. Styles 1 to 3 flicker.
Give a switched lamp a name and `style="own"`. A cone can take
`spot=((0,0,-1), 15, 30)` in degrees. Use `r.glow(mat, colour)` for
indirect emission. Keep each face within reach of at most three varying
styles. Further styles can be discarded. A shaft of light is a visible
sheet. Put a lamp near it to light the walls.

`r.thing("dog", (0,2,0), 90, 1, name="Scout", target="Gate")` supplies
up to six signed integers after yaw. Check the game for their meanings.
Append kinds in `tools/kit/kinds.py` and run that module to update
`things.h`. Use named figure things for round furniture and piece
assemblies for joinery. The sampler shows the masonry, stair and mine
helpers. See `architecture.py` and `details.py` for all signatures, including
`ruined`, `scatter`, `roots`, `crystals`, `web`, `chain` and `hanging_lamp`.

A start thing or the first `r.nav(at)` anchors the reachability check.
The player graph samples a .75 m grid with 1.2 m upward jumps and gaps
up to 4 m in eight directions. It checks headroom and treats doors as
open. The game uses a separate creature graph. A red spot on a map can
be reached but has no sampled return path. Check it in play, especially
near water, thin platforms, moving parts and jumps between grid lines.
The checker also flags unsupported things, buried lights, gaps around
portals and zones with no lamp of their own. Deliberately flying objects
or borrowed light can account for those warnings. Storey values are **cut
heights**, usually a metre above the floor. For vertical sections use
`("x", east_coordinate)` or `("y", north_coordinate)`.
