# OVERDRIVE 2 — LAMPS ON

![A red car with a grey door and a 7 on it in the yard of a house, at dusk, under the title](../../docs/overdrive2/cover.png)

## Grand Prix

*Twelve cars, three laps, no brakes to speak of.*

<p align="center">
  <img src="../../docs/overdrive2/gp_start.png" width="49%" alt="Twelve cars at the start on a coast road at noon, a full stand beside it">
  <img src="../../docs/overdrive2/gp_night.png" width="49%" alt="A pack of cars on a wet street between neon signs">
  <img src="../../docs/overdrive2/gp_cups.png" width="49%" alt="Four cassettes on a page: Lamp Cup, Neon Cup, Snow Cup, Midnight Cup">
  <img src="../../docs/overdrive2/gp_roofs.png" width="49%" alt="Cars leap from the roof of one cable car to the next, high above the snow">
  <img src="../../docs/overdrive2/gp_hotel.png" width="49%" alt="Cars race in the snow towards the awning of a grand hotel, and into its lobby">
  <img src="../../docs/overdrive2/gp_wall.png" width="49%" alt="The road stands up into a wall, and one drives on up it">
</p>

The first line of the title page. Pick a cup (each is a cassette), a car and how fast it is to be, and four times
`Space` after the title the lamps over the start go on. Everybody on the grid is somebody from the night: the lady in
the white cabriolet, the sergeant, the lorry with eighteen wheels, the dog.

- **CUPS**: four races, points for all twelve places, a trophy, and now and then a new car. EVENING is for getting to
  know the roads, NIGHT for racing, MIDNIGHT for those who know them by heart.
  - LAMP CUP: Corniche, Harbour Lights, Neon Mile, Salt Flat Sprint
  - NEON CUP: Signal Street, Upside Down Docks, Ferry Hop, Rain Ring
  - SNOW CUP: Eleven Bends, Gondola, Grand Hotel, Ice Tunnel
  - MIDNIGHT CUP: Drowned Road, Pipe Works, Lighthouse Spiral, The Whole Night
- **ONE RACE**: any track by itself. **THE CLOCK**: alone, with three pushes, against the pale cars of
  your best run and of the best driver's.
- **LAST LAMP**: five tracks without a stop, a lap each. After every lap the last two lose their lamps and stay.

| Key | In a race |
| --- | --- |
| `W` | go; step on it as the third lamp comes on, and you are away before the others |
| `Space` | tapped, a hop (also over a puddle); held in a bend, a drift: the longer, the harder it pushes when you let go; at the edge of a ramp, a trick, and a push where you land |
| `Shift` | overdrive, as long as there is light in the bar under the speed: drifts and other people's slipstream fill it |
| `F` | play the cassette. What can be dropped hangs behind the car as long as you hold the key, and takes a blow for you; with `Shift`, when there is no overdrive left, it flies ahead, and a flare played while you look back flies back |
| `Q` `E` | jump a lane aside: as soon as the display asks for it a flare misses, and a rope tears; also good for shoving somebody |
| `Z` `C` `P` | look back, another view, pause |

A green arrow of lamps stands where a way branches off that is worth taking, a red cross while it is shut; some of them
open only in the last lap. Drive over the arrows on the road, collect the small lamps (each makes the car a little
faster, a blow scatters some of them), take a cassette from the rows that hang over the road. What is in it depends on
where you are: whoever leads gets what one leaves behind, whoever is last what carries one forward, and that may be a
bus. Whatever hits you says what it was and whose, over the roof of your car.

Nobody on the road cheats: the eleven others have the same car arithmetic as you, turn a wheel, drift, and get their
speed from drifts, ramps and slipstreams (`gp_driver.c`). Those near you
wait for you a little or stay behind you; whoever is far away drives his own race, and has better and worse days. In
the NIGHT class somebody who drives well wins three races of four, somebody who drives so-so two of five, a beginner
hardly ever; in the EVENING a beginner wins two of five. Nobody is hit by the others more than three, four or six times a race.

## The night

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
| `C` | another view: behind the car, low, over the bonnet |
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
  the next picture, and when all are late, things far away become plainer. The game runs its
  next beats while the others have already begun with the picture before.
- `film.c`: films on walls are drawn from figures in tiny scenes while they run.
- `synth.c`, `mix.s`: engine, tyres, rain, rooms, every voice's hum and two dozen pieces of
  music in layers, all worked out while it plays.
- `gp*.c`: the Grand Prix. A track is a road file like any region; its lap becomes a row of steps of four metres, so
  that places, short cuts and the line one drives are plain numbers along it.
- `car.c`, `rival.c`, `odette.c` and those after her, `thing.c`, `traffic.c`, `r_*.c`: the
  game itself. It is integer arithmetic sixty times a second with no input but the player's,
  so the same hands always give the same night; that is how it was tested.

## Checking it

```sh
make -C root/overdrive2 host-test       # on the development machine: every script of tools/host/scripts
make overdrive2_guest.summary-test      # on the emulated one: the same hands give the same night, and the same races
make overdrive2_sound.summary-test      # the sound keeps up, and nothing clips
```

`tools/host/play.c` plays by a script or by itself: it knows the way over all junctions
(`go`, `leave`), drives to everything that can be found (`finds`), tries every gap at every
speed (`gaps`), and lets a careful, a middling and a careless player fight the same duel as
often as one likes (`duels`). `scripts/night.txt` is a whole night from the title to the
last page. `tools/mkroad` looks for faults in the roads themselves: ground that comes
through the asphalt, things that stand on it, views that cost too much.

`overdrive2 drive REGION 6` lets somebody drive by himself for a minute and writes the
pictures a second of every three of them to `/overdrive2/drive.txt`; `overdrive2 prix TRACK 6` does the same
with a race that nobody plays. `tools/host/bot_gp.c` lets a good player, a middling one and a beginner race as often
as one likes and prints the places.
