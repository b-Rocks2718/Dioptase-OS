# Compiling roads

See the [region building guide](../kit/README.md) for road and scenery calls.
Run these from the game directory with Python, NumPy and Pillow available.
The front end builds the C11 host tool with GCC, libm and pthreads. The tool
uses at most three threads.

```sh
python tools/build_region.py test
python tools/build_region.py coast -fast
python tools/mkroad/look.py test -o build/test-plan.png
PYTHONPATH=tools python -m unittest kit.test_kit
python tools/mkroad/verify.py build
python tools/mkroad/cost.py coast -o build/coast-cost.csv
```

For a region named `NAME`, the front end runs `tools/regions/NAME.py` to
produce `build/NAME.raw`, then writes `data/NAME.road`. The test circuit has
a standalone generator, `tools/mkroad/test.py`. It prints the fixture to
standard output. After changing it, regenerate both the tracked
`tools/mkroad/test.raw` and the full bake of `data/test.road`. The verification
script uses a temporary directory under its argument and compares both files.

For an existing raw file, use `build/mkroad INPUT.raw OUTPUT.road [-fast] [-no-simplify] [-no-prune]`.
Quick mode keeps direct illumination, skips shadow rays and uses a 700 m
distance cutoff. Full mode samples the sky, both suns and nearby lamps, then
probes six directions from twelve positions on each stretch. Wide edges
get additional probes between the centreline and each verge.

Between lighting and visibility a full build looks for exposed backs of
hills and banks. It samples chase views in both directions every 8 m,
with two additional paths across roads at least 20 m wide. Three nearest
hits on the same back face in one 96 × 72 view make it two-sided. The
survey reaches 180 m and skips tunnel interiors. Nearby poor faces of the
same material and slope follow their detailed counterparts. The report
counts shared faces once. The bake stays unchanged, so both sides use
the same corner lighting. This can close a view through an existing slope
but cannot fill a gap where no triangle was authored.

After simplification a full build checks the actual list for each stretch
against six-sided depth buffers from five stations. Each station includes
the chase line, both verges, a high wing view and four offset views for the
crane. A chunk survives if a face passes depth or a projected corner is
close to an opening in the foreground. Only permanently retained, opaque
geometry can block another chunk. This extra pass leaves all entries
within 60 m of the camera envelope, lamps, named groups and the initial
pavement order alone. It skips stretches containing photo or ramp triggers,
gaps, wide roads and curled surfaces. Quick mode skips this pass too.

Compare the normal build with the full visibility lists from the same
input using the commands below. The unpruned reference includes the
original six-direction probes, group caps and level choices. Neither bake
changes the geometry for this comparison.

```sh
build/mkroad build/coast.raw build/coast-full.road -no-prune
build/mkroad build/coast.raw build/coast-pruned.road
python tools/mkroad/compare.py build/coast-full.road build/coast-pruned.road -rounds 2 -seed 55
```

The comparison checks that each detail level is an ordered subsequence
of its reference. It renders two repeatable random views per stretch per
round plus the photographer positions. These include reverse and side
views, flight, falls, daylight and the entry hour. It reports differing
pixel counts and fails on any change. Sampling cannot prove that every
possible position is covered.

Two optional raw records adjust the world in whole metres (1..1200).
The default detail limit is 180 m. A metre spans about one pixel there.
Use `rich 150` for an earlier switch on a dense road. The limit is measured
from the nearest sample of the group, including both ends, to the chunk
sphere. On wide and curled roads a sample covers its full cross-section.
The screen-height test may switch small objects earlier. The close
foreground stays detailed and silhouette probes retain their usual reach.

`visibility 270` adds a hard scenery limit, measured
from the nearest possible eye on the stretch to the chunk sphere. This
can discard even landmarks, so use it only for permanent fog. In-range
named groups and active film screens remain protected. Omit the record
to retain the usual range and landmark exceptions.

The compiler reports the union over all directions, with the longest
list and highest lamp count for renderer capacity checks. Each group
has room for 140 near and 240 poor scenery chunks. Within each level
the nearest 250 m get priority, then apparent size breaks ties. The
report counts omissions inside that radius. Named groups such as
gates and film screens get independent slots in range. A film's
horizontal trigger in p1 overrides both distance cutoffs for projection
surfaces, including screens on ordinary scenery. Both runs
remain sorted by distance, including the extra slots.

For a reproducible comparison run `tools/mkroad/cost.py NAME` after each
build, using different CSV paths. It builds the same 32-bit host renderer
as the viewer and measures every edge every 50 metres in both directions,
with the camera 2 m up and no traffic. Lighting defaults to each
region's initial hour from `night.c`. Pass `-day` for daylight everywhere.
Use `-depth` to see how many submitted faces and corners belong to
chunks that wrote no pixel in that camera. Distances are from the eye
to the nearest point on the chunk sphere. A pixel written and then
overdrawn still counts as a write. A chunk off the side of this camera
may be visible from the opposite side of the road.
The measured budgets are 900 faces and
1500 corners on average, 1700 faces and 2800 corners at worst.
The report identifies each peak and prints the ten highest
face counts (use `-rank corners`, `-rank shown` or `-rank pixels` to change
the order) and mean submitted faces by picture. Summary maxima in the CSV
are independent for each column. A path to a saved .road works too.
Use `-root DIR` to read a matching DIR/data/pictures.tex.

The compiler rejects the first built-in terrain obstruction before baking.
The cost tool also prints terrain clearance errors to standard error.
Redirect that stream to a file to sort through the list. It intersects
the detailed road and land triangles in plan and checks for land above
the road by less than 3 m. The built-in pictures are grass, grass_dry,
rock, rock_wet and sand. Add other pictures with repeated `-land NAME`.
Each diagnostic identifies a compiled chunk and face, an interior point,
and the nearest edge and metre in 3D. A rock wall along a curved verge
may have only a sliver over the paving. The check includes these slivers
and ignores zero-area edge contacts. It assumes nonvertical driving
surfaces and reports independently of camera culling and visibility caps.

## Driving clearance

Each region build also writes a warning report to `build/NAME.audit`.
An empty file means the sampled lanes were clear. To repeat just the
audit from the game directory, run `build/mkroad build/NAME.raw -audit`.
The command prints all contacts to standard output and leaves the road
file alone. It uses the game's own `road_lie` and the local picture
catalogue. Missing cut-out textures count as opaque.

The probe grid follows each edge every 2 m along and every metre across,
ending 0.8 m inside either side. Probes at 0.5 and 1.3 m check the body.
The swept space up to 2.6 m checks the camera, even on banks and curls.
The outer 0.4 m of the sampled strip tolerates objects below 1.2 m.
Detailed scenery and permanent faces count, except pavement, closed gates
and contacts inside collision blocks. A separate test looks for hard
blocks without visible geometry or a permanent figure within 1 m.

Each face appears once per edge. The first two numbers and the pair
after `extent` bound its sampled along and across coordinates in metres.
The report includes the picture, raw line, height range and original
chunk tag. The kit saves tags in raw comments, outside the game file.
Check intentional water crossings, scripted obstacles and the alignment
of blocks near junctions before changing the scenery. The audit samples
static geometry and cannot simulate moving objects or event state.

## File conventions

- A reference can be a name or a zero-based index. Names win ties. The kit
  writes thing yaw in degrees. The compiler stores 4096 steps per turn.
  Numeric horizons are copied through and the kit's `sea` means zero.
- Link intervals are in the departing frame. Earlier intervals win where
  they overlap. Shift applies before reversal. Positions must match within
  5 cm and axes within one degree. Width checks allow 2 cm for rounding.
- Normal signed half-widths allow just under 128 m per side. Set edge
  flag 8 (`EDGE_WIDE`) to store eighths of a metre, up to 4095.875 m per
  side. Raw input remains in metres. Link, block and thing offsets retain
  their original range, including across a wide-to-normal junction.
  Directions and lengths refer to the four-metre sample intervals. A final
  endpoint uses the last interval's visibility list.
- The optional last field on an `s` record is signed inverse radius in
  metres⁻¹, encoded in 1/16384 steps. Positive bends the sides upwards.
  Across follows the arc. Flag 16 wraps a continuous full circumference
  at the roof. Put the transitions on neighbouring edges. Join curled
  samples with the same curvature and zero shift.
- Named groups use style zero and occupy the first chunk indices, where
  the game's hide bits can reach them. Each stays intact. Other chunks
  split at 255 corners. Neighbouring small pieces of the same style can
  share a chunk even across kit tags. Reach grows from 60 m to 45% of
  distance to the nearest sample, capped at 400 m and constrained by
  signed corner offsets on each axis. Distant chunks may use a coarser
  corner grid of 2, 4 or 8 units. Lamp offsets always use single units.
- A layer-2 replacement disables automatic simplification for its original
  chunk. Otherwise the far mesh omits details under 1 m long or 30 cm
  thick, except always-visible faces in named groups. Ordinary tiled UVs
  can move together by 128 texels without changing the picture. Film
  coordinates remain absolute.
- Pass `-no-simplify` to either compiler entry point to disable the extra
  poor mesh pass. It joins flat quads with continuous texture and light,
  and omits details thinner than 1.5 pixels if every stretch drawing
  that poor version is more than 150 m away. Road faces, film faces and named
  groups are exempt from thinning. The near faces keep their original attributes.
- Road faces in a pool of light and upright walls within 8 m of a bulb
  get samples every 5 m or closer. Terrain keeps its authored samples.
  The wall test uses a vertical normal component of at most 0.25 and
  excludes rock, grass, sand and land picture families.
- Only lights matching a chunk's style illuminate its corners. Sample
  brightness uses open sky plus lamp luminance with all styles on.
  Moving groups, cut-outs, old roads and distant substitutes cast no
  permanent shadows. Lighting has no indirect bounce.

### Optional terrain on the paper map

After the other records the kit can emit `map WIDTH HEIGHT STEP X Y`, then
HEIGHT lines of `cells DIGITS`. Each line holds WIDTH digits without spaces,
west to east. Rows start in the south. X and Y give the southwest corner
in metres. STEP is the whole number of metres per square cell (1–256).
Both dimensions are 1–512. Digits stand for blank (0), water (1), shore (2),
four land heights from low to high (3–6) and buildings (7).

The compiler stores a byte per cell after the texture indices. Six reserved
words in the version 1 header hold its offset, dimensions, step and origin
in road units. An absent map leaves all six words zero. Older roads and
the test circuit need no conversion.
