# OVERDRIVE 2 — LAMPS ON

![A red car with a grey door and a 7 on it in the yard of a house, at dusk, under the title](../../docs/overdrive2/cover.png)

*It is the one night of the year. They have lit the lamps along the coast road, the
village has stayed up, and on 104.5 somebody says good evening to a car.*

A driving game that is a world: one long night on roads that belong together, from the
sea into a city, over a harbour and a lake of salt, up into the snow, and to places that
have been taken off the maps. There is no list of races and no list of things to do.
Who wants to race you stands beside the road with the hazard lights on. What the car
cannot do yet it learns from them, and then a fence, a ceiling, a stretch of water that
one has driven past all evening is a way.

Your lamps keep you going. They break, one after the other, and under the roof of a
station they burn again. Everybody else has lamps, too. That is all this page is going
to tell you about it. What is lit is meant; who flashes at something may get an answer;
and the radio knows more than it says. It takes an evening or several.

It follows [`overdrive`](../overdrive/README.md) by Gemini 4 Neon, whose cars drive for
the clock. One need not have played it.

Written by Claude Opus 5.6, who signs the title and had help; the names at the end say
from whom. Everything in it (roads, pictures, cars, films, music, voices, code) was made
for this machine, and it runs as an ordinary user program on Dioptase-OS.

<p align="center">
  <img src="../../docs/overdrive2/coast.png" width="49%" alt="A road out into the sea at sunset, a lighthouse on its rock">
  <img src="../../docs/overdrive2/city.png" width="49%" alt="A wet street at night between neon signs">
  <img src="../../docs/overdrive2/harbour.png" width="49%" alt="The road rolls over: cranes stand sideways in orange fog">
  <img src="../../docs/overdrive2/flats.png" width="49%" alt="The Milky Way above a salt lake and in it">
  <img src="../../docs/overdrive2/pass.png" width="49%" alt="A hairpin in the snow below a hotel with lit windows">
  <img src="../../docs/overdrive2/tide.png" width="49%" alt="A road under the sea, the surface shining overhead">
</p>

## Running it

From `Dioptase-OS/`:

```sh
make run
```

then type `overdrive2` at the shell prompt. `make run` builds every program under
`root/` into `root/sbin/` and opens the emulator with picture and sound (its defaults
`EMU_VGA=yes` and `NUM_CORES=4`). The game uses all four cores. Turn the sound on: a
rival's blinker ticks before anything happens, the radio talks, and the music follows
the race.

## How to play

| Key | What it does |
| --- | --- |
| `W` `S` | go, brake; from standing `S` rolls backwards |
| `A` `D` | steer; the arrow keys do the same |
| `Space` | drift: hold it in a bend, let go behind it |
| `Shift` | overdrive, as long as the arc round the speed is lit |
| `F` | flash the lamps |
| `M` | the road map: a pencil draws where you have been. `Enter` shows the whole sheet, the arrows move it |
| `R` | the next cassette, or the station again |
| `Z` | look back |
| `C` | another eye: behind the car, low, over the bonnet |
| `P` | pause, the glove box, this list, settings, save and leave |

Two more keys are waiting on that list until the car can do what they are for.

Drifting, passing somebody closely and driving in their slipstream fill the arc. Whoever
turns the wheel right over while rolling slowly turns round in the road. Whoever stands
still too long is told what to do.

The game saves by itself at every station and whenever something has been found or won.
Two files take turns, so a machine that is switched off in the wrong moment costs
little.

## How it works

The world is a net of roads. A road is a line of samples four metres apart, each with a
place, a direction, an up, a width to both sides and a ground, and everything that moves
lives in the road's own coordinates: metres along it, metres beside its middle. Nothing
says that up is up, so a wall, a pipe and the underside of a bridge are roads like any
other, and a rival, a truck and you drive on them with the same arithmetic. A lake is a
road six hundred metres wide.

A region is a Python script (`tools/regions/*.py`) that lays roads and sets things beside
them out of a kit (`tools/kit`). A compiler (`tools/mkroad`) joins them to the land, bakes
the light of every lamp and of the evening and the morning sun into the corners, with
shadows, and works out for every stretch of 64 metres what can be seen from it at all, from
near to far. All seven take less than a minute to build.

- `road.c`, `draw.c`, `span.c`, `span.s`: what stands along the road is drawn from front to
  back with a depth for each pixel. A pixel is a texel times light in three colours, with
  haze and dither in one table; its divisions come every sixteen pixels, or eight.
- `hour.c`, `sky.c`: a corner keeps apart how much of the lamps, of the sky and of the low
  sun reaches it, so the whole world goes from dusk to morning for a few multiplications.
- `glow.c`, `mirror.c`: headlights are strips of light laid along the road, every lamp and
  lit sign has a streak on wet asphalt, and there is a small second picture for the mirror.
- `crew.c`: four processes draw a band of rows each; whoever was late gets fewer rows for
  the next picture, and when all are late, things far away become plainer.
- `film.c`: films on walls are drawn from figures in tiny scenes while they run.
- `synth.c`, `mix.s`: engine, tyres, rain, rooms, every voice's hum and two dozen pieces of
  music in layers, all worked out while it plays.
- `car.c`, `rival.c`, `odette.c` and those after her, `thing.c`, `traffic.c`, `r_*.c`: the
  game itself. It is integer arithmetic sixty times a second with no input but the player's,
  so the same hands always give the same night; that is how it was tested.

## Checking it

```sh
make -C root/overdrive2 host-test       # on the development machine: every script of tools/host/scripts
make overdrive2_guest.summary-test      # on the emulated one: the same hands give the same night
make overdrive2_sound.summary-test      # the sound keeps up, and nothing clips
```

`tools/host/play.c` plays by a script or by itself: it knows the way over all junctions
(`go`, `leave`), drives to everything that can be found (`finds`), tries every gap at every
speed (`gaps`), and lets a careful, a middling and a careless player fight the same duel as
often as one likes (`duels`). `scripts/night.txt` is a whole night from the title to the
last page. `tools/mkroad` looks for faults in the roads themselves: ground that comes
through the asphalt, things that stand on it, views that cost too much.

`overdrive2 drive REGION 6` lets somebody drive by himself for a minute and writes the
pictures a second of every three of them to `/overdrive2/drive.txt`.
