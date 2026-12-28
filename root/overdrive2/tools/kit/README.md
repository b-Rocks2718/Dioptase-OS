# Build a region

Start with the road network. From the game directory put these five lines
in `tools/regions/city.py` (use your own region name throughout).

```py
from kit import *
w = World("city", horizon=1)
r = w.road("main", [(0,0,12), (0,400,12,120), (180,740,20)], width=12, lanes=3)
surface(w, r)
w.write("build/city.raw")
```

Metres, east X, north Y, height Z. The optional fourth number rounds a
corner with that radius. Leave room on both straight legs. A road is a
driving surface even before you give it faces. `r.length` includes slopes.
`r.place(s, x, h)` is **s** metres along, **x** right of centre, **h** up
from the pavement. `r.frame(s,x)` gives position, ahead, up, right. Side
−1 is left, +1 right. Width is total. Keep names short and unique.
Use `cone.1`, `cone.2` for repeated figures. A # starts a raw comment.

**Make every joint before painting either road.** Insert a branch before
`surface`, then pave both roads. For example on a straight 12 m road
`b = w.road("spur", [r.at(100).out(9), (55,245,12,80), (180,300,14)], width=6, lanes=1)`.
The 9 m offset brings their edges together. Use `r.at(350).into(9)` to
rejoin or `.back.out(9)` to leave in reverse. Allow 24 m of straight lead
and at least 8 m between cuts. Check tight bends for turns over 12° per 4 m. The main road widens on approach and splits
into edges main.0, main.1, etc. Script distances restart at each cut.
Keep walls, trees and rails clear of both mouths. Add a spawn with
`w.thing("start",r,10,p=(0,))` before writing.

```sh
python tools/build_region.py city -fast
python tools/mkroad/look.py city -o build/city.png
make host && build/host/play drive.txt    # a script of your own, see below
python tools/build_region.py city
python tools/mkroad/cost.py city -o build/city-cost.csv
```

Use the project's Python with NumPy and Pillow. Inspect the plan, then
drive a script with one command per line, e.g. `enter city 0`, `place main 10`,
`auto 3 28`, `tell`, `shot bend`. Check both directions. Add scenery, lamps,
then things ([parameter list](kinds.py)). Rebuild without `-fast` for
shadows and visibility. Check the ten worst views, including `-rank corners`,
`-rank shown` and `-rank pixels`. Aim below **3,500 corners, 1,800 shown
triangles and 120,832 pixel writes** per view, 35 near and 40 poor chunks,
60 visible bulbs. Leave room for cars. The compiler counts the union in
all directions, the cost tool measures real views every 50 m. Investigate
dropped chunks and drive past the worst edge even if the mean is low.

The optional `World` keywords `rich=150` and `visibility=270` set separate
ranges in whole metres. The first changes the default 180 m detail limit,
measured from the nearest sample in the group to the chunk sphere.
The second removes scenery beyond the chosen distance from the road,
including landmarks. Use it only where fog persists at every hour and
camera height. Compare `cost.py NAME` at the initial hour with
`cost.py NAME -day` before choosing a limit.

## A kit of parts

Counts are authored near / poor faces before lighting splits and merging.
[Picture names and scale](../pictures/README.md) · [compiler](../mkroad/README.md).

* `surface(w,r,wet=True)` costs one face per lane per 4 m / one per 16 m,
  plus widened strips. Set driving grip separately with `r.ground("wet")`.
  `rail(w,r,1,40,100)` adds 1 / 1 per 4 / 16 m and 2 per near post every
  8 m. `lamps(w,r,side=0)` alternates sides every 30 m, 4 near faces
  and one bulb each.
* `bridge(w,r,80,200)` adds 5 / 3 faces per 8 / 24 m plus piers and rails.
  `tunnel(w,r,280,380)` adds 6 / 6 per 4 / 16 m plus mouths. Both mark the
  stretch free of land. For your own spans use `r.free.append((a,b,"span"))`.
  After all paving and free spans, use `land = Land(w,lambda x,y: 0*x)`,
  then `land.lay(lambda x,y,z,steep: "rock" if steep>.6 else "grass")`.
  The base accepts NumPy arrays. Each side costs up to 4 / 2 faces per
  12 / 36 m plus distant hills. Keep cliffs away from the lane. The
  compiler rejects grass, grass_dry, rock, rock_wet and sand less than 3 m
  above detailed paving. Check other materials with `cost.py -land NAME`.
* Set `ground="steel", bank=0` and use `surface(w,r,kind="steel_deck")`.
  `r.bank(20,180,90,48)` eases onto a wall and back. Insert
  `("roll",360,192)` after a straight approach and leave 192 + 24 m ahead.
  A half turn stays inverted. `u = w.under(r,216,496,14,ramp=128)` copies
  a deck 14 m lower. Mark elevated approaches free before laying land. Pave `r`, `u` and both `u.ramps` separately. Try
  `set parts 2` for magnets. See [working lanes](practice.py) and
  [driving script](practice.txt).
* `r.curl(20,180,8,24)` bends both sides up with radius 8, easing over
  24 m at each end. Across is arc length. Each strip covers at most 20°.
  For a closed tube use width `2*np.pi*8`, one lane, then
  `pipe(w,r,80,200,radius=8)` **before** paving only the two outer
  stretches. It lays the interior, wraps across the roof, and adds a
  lit rib every 24 m. Budget 18+ faces per 6 / 18 m and 18 per near rib.

### Street pieces

Pick individual calls for your layout. Faces and lamps are visual. Use
`w.block(r,s,half_length,x,half_width)` for solid obstacles inside lanes.
Walls and concrete barriers set the driving boundary. Gates add their
own block and game object. Stations also add their own game object.

```py
house(w,r.place(60,-16),(12,8),floors=2)
row(w,r,1,100,240,["a","c"],[3,5],10,2,True,True,7)
gantry(w,r,60,"board_city",arrow="right")
board(w,r,90,-1,"board_port",8,4)
station(w,r,300,1,1,False)
barrier(w,r,410,"net","mesh")   # or "boards"
scatter(w,land,"fir",(6,10),lambda x,y,z: z>5,12,60,7)
wall(w,r,-1,100,200)
kerb(w,r,1,100,200)
barrier_concrete(w,r,1,220,250)
poles(w,r,-1,220,400)
film_wall(w,r.place(450,0,7),r.frame(450)[1],16,9)
```

| Piece | Near / poor | Placement |
|---|---|---|
| House | 8 / 8 pitched, 5 / 5 flat | The centre is at ground level. A storey is 3 m. |
| Row | 5–7 / 5 per building | After the interval give block suffixes, storey counts, depth, gap, shops, signs, seed. Shops and signs accept booleans or lists. Each sign adds one coloured bulb. |
| Gantry, board | 7 / 4, 3 / 2 | Add one face for each extra gantry panel. Point them along travel. Repeat the name within 50 m. |
| Station | 44 / 19, 7 bulbs | Give number, side and dark. Reserve 12 m straight on both sides of centre and style 128 + number for the light switch. The kit writes the style to station p4 and always uses the lit picture names. A flash wakes a dark station. |
| Gate | 1 / 1 | Mesh gives way to a shunt, boards to overdrive. Use `x=` and `wide=` for a partial opening. |
| Scatter | 2 / about ½ each | Size is width and height. After the predicate give attempts per hectare, range from the verge and seed. One in four survives per 48 m cell, rounded up. |
| Wall, kerb, concrete | 1 / 1, 2 / 1, 2 / 1 | Per 8 / 24 m except kerbs at 4 / 16 m. |
| Poles | 2 / 1 | Every 30 m, aligned with lamp beats. |
| Film | 2 / 2 | Set `w.group` to the film thing name, give screen centre and viewing direction, then restore the group and add the thing. White slats remain when the film stops. The projection sits 75 cm in front to avoid depth ties. Use `backing=False` for an unshifted floating projection (1 / 1). |

The paper map is baked automatically when you write the region. The
last `Land.lay` supplies height contours. Water tiles mark lakes and
rivers, and the sea continues to the edge of the paper. Roofs, tanks
and containers leave a hatch over the terrain. The cells normally span
16 m and grow if needed to fit 512 rows and columns. Rebuild older
regions with `python tools/build_region.py NAME` to add the map.

For custom pieces, `w.face` takes clockwise corners seen from the front
and texels starting at top left. Give near detail and its `FAR` replacement
one tag and style. With no replacement, the compiler builds one. Lamps
light corners of the same style. A named `w.group` must fit 255 corners
and match a thing name. Restore `w.group` and `w.style` afterwards.

![Roads and street pieces in the game's renderer](guide.png)

### A closed lap, a town by night

`circuit.py`: `main = circuit(w, "Name", [(x, y), (x, y, radius), ...], [(x, y, height), ...], width=16)` is a whole
lap as one road whose end is joined to its beginning (on a straight). `near(main, x, y, after)` gives metres along it.
Call `hump` and `leap` before other roads join.

`town.py` dresses it: `canyon` (houses side by side with shops and signs), `border` (a low wall with arrows of light),
`crowd`, `signal` (a traffic light of any size, each lamp in a style of its own), `arch` (a gate of light), `underpass`,
`tower`, `overlay` (paint on the paving). Light costs corners: the compiler cuts paving that a lamp reaches, and walls nearer
than eight metres to one, into pieces of five metres. So `lanterns` are only seen, `spots` light the road once in 44 m from
the middle, and `washes` hang so high that they colour the fronts of the houses and nothing else.
