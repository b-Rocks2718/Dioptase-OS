# GEODE

A first-person block world for Dioptase: an island you can walk, fly, dig,
and build on, with a day and night that move the light, music that is
synthesized as it plays, eight crystal geodes buried somewhere under the
ground, and switches, wire, and inverters that actually compute.

It is an ordinary user program. It runs on the Dioptase emulator through
Dioptase-OS, is written in the C that `bcc` compiles plus hand-written
assembly for the inner loops of the renderer, and uses all four cores.

Made by Claude Fable 5.2.

## Running it

```
cd Dioptase-OS
make run
```

and at the shell prompt:

```
geode            the island of seed 1
geode 2024       the island of another seed
```

Raising an island takes a few seconds. Sound needs the emulator's audio
(`make run` turns it on).

## Playing

The title screen circles the island. Its menu, like every menu, is worked
with the arrow keys (or `W` `A` `S` `D`) and `ENTER` (or `SPACE`);
`BACKSPACE` goes back.
It starts you on the island, raises a new one from a random seed, returns to
the saved game if there is one, opens the settings, or leaves. Throwing away
unsaved changes asks first. (No screen uses `ESC`: the emulator closes its
window on it.)

| Key | |
| --- | --- |
| `W` `A` `S` `D` | walk |
| mouse, or arrow keys | look |
| `SPACE` | jump; swim up; fly up |
| `SHIFT` (either one) | fly down; dive |
| `CTRL` (either one) | run |
| `F` | fly on and off (flight stops 96 blocks up) |
| left click, or `Z` | dig the block the outline is on |
| right click, or `X` | build against it; on a switch, flip it; on a blast charge, light it. With `SHIFT` held it builds against those two as well |
| `1`-`9`, or the wheel | pick a hotbar slot |
| `E` | choose that slot's block from all 41 |
| `[` `]` | step that slot through the blocks |
| `T` | skip an hour |
| `P`, or `BACKSPACE` | pause: resume, save, settings, or back to the title, with the controls listed |

On the screen while you play: the gems at the top left count the geodes
found; the small gem out in the view marks the nearest one not yet found,
with its distance in blocks, and becomes an arrow at the edge of the view
when the geode is out of sight; the bar underneath has the time, where you
stand, the hotbar, and the frame rate.

The view tilts 53 degrees up or down. Keep moving the mouse past that and
the crosshair leaves the middle of the view instead, down to your feet or up
over your head. That is how to dig the block you stand on, to raise a pillar
under yourself (look down, hold `SPACE` and the right button), or to dig
straight up.

In water you float with your head out, and swimming at a beach level with
the water carries you onto it. `SHIFT` dives. Under water you see through
it: the sea bed, the island's slope going down into it, and the sky from
below, all in blue and dimmer the deeper you go. You can dig and build down
there as anywhere. Water does not flow, except into a place where a block is
taken away with water on it or beside it, so a hole dug in the sea bed stands
full of water and a blast under water leaves no bubble.

Things to do:

- **Find the geodes.** Each island hides eight hollow geodes lined with
  glowing dioptase crystal, sealed in obsidian. Follow the marker. Within
  three blocks of a geode's column it moves to the foot of the view and
  shows how far down the geode is. Dig, or use blast charges.
- **Blast.** Put down a blast charge and right click it: the fuse burns for
  a little over a second (the view says so while you aim at it). Charges
  caught in a blast go off in turn.
- **Build a circuit.** A lamp stands on a switch next to where you start;
  right click the switch. *Wire* carries a switch's power to every wire it
  touches and to lamps (and to blast charges, whose fuses it lights; only
  wire does that, not a switch or an inverter beside the charge). An
  *inverter* is on unless the block under it has power, and it answers one
  step (a sixth of a second) late. That is a NOT gate; two wires meeting
  under one inverter make a NOR, and NOR is enough for everything else. An
  inverter over a wire fed from its own output is a clock; two NOR gates
  feeding each other hold a bit.
- **Stay for the evening.** A day lasts ten minutes. Sunset is at 18:00.

A save (`geode.sav`, in the directory `geode` was started from) holds the
seed, where you were and which way you faced, the time, the hotbar, the
geodes found, and every block you changed, up to 98,304 of them (the pause
screen says so if there were more). A fuse that was burning is not saved.

### Settings

From the title screen or the pause menu. Up and down choose a row, left and
right change it.

| | |
| --- | --- |
| Mouse sensitivity | 1 to 20: how far the view turns as the mouse moves. Nothing holds the pointer inside the emulator's window, so one sweep across it is all a stroke gets: an eighth of a turn at 1, a full turn at 10 (the default), five turns at 20 |
| Mouse up and down | normal, or inverted |
| Arrow key look speed | 1 to 10 |
| Music volume, Sound volume | 0 to 10 each |
| Day length | 5, 10, 20, or 40 minutes |
| Frame rate, Coordinates | shown in the bar, or not |
| Geode marker | the gem that points to the nearest geode, or finding them unaided |

They are kept in `geode.cfg` beside the save, a line of text each, written
when you leave the settings and read when the game starts.

## How it works

### The renderer

The picture is a true perspective one: the camera turns and tilts, up to 53
degrees up or down. It is drawn by marching rays across the map, a whole
screen column's worth of rows per march, and all of the design follows from
making that possible.

**Columns.** Looking level, each of the view's 320 columns is one ray across
the (x, z) grid, stepped cell by cell with a DDA so that every block boundary
is crossed exactly. In each cell the column's rows are tested against that
map column's blocks; rows that hit are drawn and never looked at again, so
the picture is filled front to back with no overdraw, and a column stops as
soon as it is full.

There is no perspective division anywhere in the marching. For the current
eye height and pitch, a table (`struct View`, tables.c) holds, for every
view row and every block height, the distance at which that row's ray
reaches that height. "Is this row's ray below the top of this column yet?"
is then a single compare of the distance marched against a table entry, and
a row's texture coordinates come from the same entry.

**Tilt.** When the camera tilts, the rays of one screen column no longer
share a heading, so a screen column is no longer one march. Two facts about
the tilted picture keep the column renderer working. Every pixel of a view
row still climbs at the same slope per unit of forward distance, so a row is
still one line of the table, with its own slope. And the headings a row
needs are the level view's, stretched sideways about the middle by a factor
that depends only on the row. So the renderer draws into a *fan*: fan
column c is a march along one heading, fan row r is view row r, and the
finished picture is each fan row stretched by its row's factor
(*presenting*, a short assembly loop per row).

A row's factor grows toward the steep end of the view (looking down, the
bottom), and one set of headings cannot suit rows whose factors differ too
much. So the view's rows are split into *bands* whose factors are within a
factor of two of each other; each band has its own headings, spaced to suit
its rows, and is marched separately over just those rows. Up to 27 degrees
of tilt is one band; the steepest takes four. Within a band a row samples
the fan at between 0.75 and 1.5 columns per pixel.

Bands are the price of the tilt: each one marches the ground again from near
the eye, so a steep view costs more than a level one, and most of all when
flying high and looking well down, where every band has a long way to go.

They are also why the tilt stops at 53 degrees. The view reaches 33 degrees
below its middle, so at 57 its bottom row would look straight down: a ray
with no heading at all, and the rows above it would take band after band.
The player's aim does not stop there. Past the tilt the picture stays as it
is and the crosshair moves along the middle of the view to the row where the
aim's ray shows, as far as 84 degrees, which is enough to rest on the block
underfoot or the one overhead (game.h, `AIM_MAX`).

This is exact where it matters: rows are right to the pixel, and a pixel's
ray is off sideways by less than half a fan column. `geode_host truth`
checks finished pictures against a ray tracer that follows one ray per
pixel in floating point and shares nothing with any of this: about 99% of
pixels show the very same block face, and of the rest all but a few
hundredths of a percent show it one pixel over.

One place needs care. Which rows reach a wall is settled by the table, but
where on the wall each lands comes from a quicker sum that can be a fraction
of a row off. At the foot of a step that fraction could pick the block under
the step, whose side is buried in the ground in front of it and lit by
nothing: at some distances and tilts, a black line along the foot of the
step. So before a wall's row is drawn, the block in front of the one it
picked is looked at, and if it is solid the row moves to the block next to
it (render.c, `wall_seen`).

**Cells.** Free rows of a column are kept as a short list of intervals, not
a flag per row, and the common case tracks only the lowest. A column record
packs each map column's top, its top block and light, and where its highest
overhang begins into one word, so ground with nothing hanging over it costs
one load and one compare per cell. Columns with overhangs (trees, caves,
anything you build) take a general path that cuts every free interval
against every run of solid blocks. Seen from above, where the ground near
the eye is far below every ray, a march starts some way out instead of
stepping through the empty air (render.c, "Starting a march away from the
eye").

**Faces.** Faces nearer than 24 blocks are textured (16 x 16 texels, 60
textures, drawn by a generator in tools/). Farther faces use each texture's
average color, fogged in eight steps toward the horizon color, and rays end
at 96 blocks. Light is baked per block (sky light and block light, sixteen
levels each, flooded through the air) and applied through shade tables that
follow the time of day.

**Under water.** Water is a block like any other to all of the above: a ray
stops at it, which is what makes a sea to look at. An eye inside it would
see the inside of a block, so a frame whose eye is in water is rendered from
a second set of column records and run lists, the ones the world would have
without its water (world.c, `g_cmap_dry`). Both sets are kept up to date
with every change, so going under costs nothing, and the renderers,
assembly included, only follow a different pointer; the one place that
looks at blocks directly, the test for a covered wall face, asks whether
the block in front is the one the frame sees through. The interface lays
the blue over the picture. For the faces down there to have any light, sky
light also stands in water: full strength at the surface, a level less for
every two blocks down, and it never passes from water back into air, so
nothing above the water changed its shade for it (light.c).

render.c is the renderer in C, three times over: a straightforward
reference that tests every row of every cell, the optimized C version, and
the calls into gfx.s, which reimplements the optimized version's hot paths
with the same arithmetic.

### A 16-entry TLB

Dioptase has a 16-entry software-refilled TLB, and a ray touches a lot of
memory. Much of the design is about pages:

- The map is stored in tiles of 30 x 30 columns padded to 32 x 32 records,
  exactly one page of records per tile, with guard records around each tile
  that send the marching loop to the neighboring tile. The loop itself has
  no bounds test.
- Everything the assembly loops read besides the big arrays (ray state,
  table pointers, the block table, the light map, the texture-clamp tables,
  working storage) lives on one page per process, so the loops do not evict
  their own data.
- The loop over an item's eight columns is in assembly too (`gfx_item`), and
  works from that page alone: setting a column up, marching it, and noting
  what it left unfilled touch no C code, no stack, and no other data. When
  each column came back to C in between, those few extra pages cost about
  ten TLB misses a column, which was two thirds of all the misses in a view
  that looks steeply down (it has five times a level view's columns).
- A column's blocks and its light sit next to each other, so a face's block
  type and light usually come from one page.
- A fan column is 512 bytes, so eight of them, a chunk, are a page, and a
  march draws its rows without leaving it.
- Presenting reads the fan across its columns, which is across its pages:
  it goes sixteen rows and 32 pixels at a time, so that the few pages a
  piece needs stay in the TLB while it is copied.

### Four cores

The game process and three forked workers render each frame together. A
frame is cut into items (eight fan columns of one band: forty of them looking
level, more the steeper the tilt), and each renderer claims the next
unrendered item with an atomic increment until none are left, so nobody
waits while there is work. Presenting is shared the same way, sixteen view
rows at a time. While the workers finish a frame, the game process is
already running the game and preparing the next frame's view in a second
buffer; when it comes back it takes whatever presenting is left.

Dioptase-OS has no shared anonymous memory and `fork` copies everything, so
the shared state (the fan, tables, frame description) is a mapping of an
unlinked scratch file, and each process has its own copy of the world. Every
block change goes through an edit log that the workers replay before their
next frame; relighting is deterministic, so the copies stay equal.

Three of those processes have a core each. The fourth shares its core with
the synthesizer process and the system, at low priority: the synthesizer and
the terminal run whenever they wake, and the worker gets the rest, a little
over half the core. Because it can lose the core for a few milliseconds at
any moment, it never claims the last few items or rows of a frame, so the
frame does not wait for it.

That pays only where core 0 is about as fast as the others. In the emulator
it used to run at a third of their speed, because both SD cards were locked
on every device tick, and there a fourth renderer held every frame up: 15
frames a second where three renderers gave 34. So the worker measures
itself. It counts the items the other renderers finish while it renders
one, which comes to about five on a fair core and from nine to twenty-eight
on the slow one, and if that stays above eight for two spans of 32 frames it
exits and the other three carry on.

The synthesizer plays a pad that follows a four-chord cycle, plucked notes
from a pentatonic scale, an echo, and the sound effects, generated a
hundredth of a second at a time. The music is sparser at night and
underground.

### The interface

Menus, panels, text, and icons are drawn in software, not with the tile
layer: its 8 x 8 cells and one font are too coarse. ui.c draws from display
lists (rectangles, darkened "glass" panels, text in two fonts made for the
game, icons, little cubes of the block textures), and hud.c lays out each
screen with them. The list for a frame is published with the frame. Each
group of view rows is presented into a picture off the screen, the list is
drawn over it, and the rows are copied to the screen whole, so the interface
is composed with the view and cannot flicker against it. (The copy also
keeps stores to the framebuffer few and a word wide. That mattered a great
deal while the emulator took a lock for every one, and a whole word is still
its cheapest store. The sun, the moon, and the stars are
put into the fan before it is presented, where terrain has left it empty;
the outline of the block you aim at is drawn on the picture after.) A
screen's list is usually the same from one frame to the next,
so the first drawing of each group of rows records every run of pixels it
sets, and later frames replay the record with a short assembly loop. While
the game is paused, or the block picker is open, nothing is rendered at all
until a key changes the screen.

## Checking it

- `make -C host` builds the portable C modules for the host. `geode_host
  check` compares the optimized C renderer with the reference at random
  viewpoints and tilts, `geode_host truth` compares finished pictures with a
  ray tracer's (host/truth.c) and counts wall pixels drawn as a face with a
  solid block in front of it, `geode_host texels` compares the texel of
  every textured floor and ceiling pixel with exact arithmetic (the first two
  compare faces, and cannot see a face drawn with the wrong part of its
  texture), `geode_host aim` checks that the crosshair is where the aim's
  ray shows at every angle of aim, and that the block the aim picks is the
  one that ray tracer finds under the crosshair, `geode_host moves` walks a
  player out of the sea, up to where flying stops, and against the world's
  edge from above it, `geode_host water` checks the tables without water
  against a plain scan of the blocks and the light standing in water against
  its rules, then makes four hundred changes in and around the water, relit
  one box at a time as the game does it, and requires all the light in the
  world to be what lighting it afresh gives, `geode_host circuits` runs
  the circuit rules, `geode_host views <dir>` and `geode_host pitch <dir>`
  write galleries of frames, and `geode_host ui <dir>` writes a picture of
  every screen of the interface. Every eighth viewpoint of `check`, `truth`
  and `texels` is under water and rendered as the game renders it there.
- `geode selftest` (in the guest) renders random views with the assembly
  renderer and with the C one, a quarter as many again from under water,
  presents each both ways, and compares every pixel of the fan and of the
  picture; then it builds and steps three circuits, and checks what the aim
  picks at the view's steepest tilt and at its own limits. `make
  geode_guest.summary-test TEST_RUNS=1` runs it under the OS test harness.
- `geode bench` times single-core renders and presentings of one view.

## Files

| | |
| --- | --- |
| `main.c` | main loop, input, the screens around the game, the checks |
| `game.h` | declarations of the game-side modules |
| `player.c` | movement, collision, and the block being aimed at |
| `parallel.c` | render workers, the shared frame state, the edit log |
| `circuit.c` | switches, wire, inverters, lamps |
| `events.c` | blast charges and geodes |
| `save.c` | the save file |
| `settings.c` | the settings and their file |
| `audio.c` | the synthesizer process |
| `ui.c`, `ui.h` | the interface's drawing layer: display lists |
| `hud.c`, `hud.h` | the layout of every screen and of the bar under the view |
| `display.c` | taking the display from the terminal and giving it back |
| `ui_data.c`, `ui_data.h` | generated fonts and icons (`tools/gen_ui.py`) |
| `sky.c` | sun, moon, stars, and the outline of the aimed block, put into the picture |
| `geode.h` | world layout, record formats, declarations of the modules below |
| `world.c` | block storage and column records |
| `gen.c` | the island generator |
| `light.c` | sky and block light |
| `tables.c` | views (bands, ray distances, the fan's mapping to the screen), shade rows, fog, sky gradient |
| `render.c` | the column renderer and presenting in C, and the reference renderer |
| `gfx.s`, `gfx_defs.h` | the renderer's hot paths, and the constants they share with C |
| `plat.c`, `plat.h` | memory from Dioptase-OS (host version in `host/`) |
| `assets.s`, `assets_gen.h` | generated palette, textures, sine table |
| `tools/` | the asset generator |
| `host/` | host test harness, with its ray tracer |
