# SKYFORGE 2 — LANDFALL

![The fighter over the first town of the colony: one Bloom is falling, two are left, and their Thornlings come from the left](../../docs/skyforge2/cover.png)

The Thorn have come down on a small green planet, and they have not come to look at it. You
fly for the colony: twenty-four missions, sixteen race courses, one endless day, and a sky
full of black shells with violet light inside.

An arcade game: in the air a second after you have chosen a mission, guns, seekers, bombs,
wingmen who talk too much, and an enemy that opens up before it fires. The land is real:
bombs leave craters in it, a torpedo tears a trench, and water runs wherever a trench lets
it. So does lava.

It follows [`skyforge`](../skyforge/README.md) by Gemini Argon: a fighter, aliens, six zones
like planets of their own, a race and a Leviathan. One need not have played it.

Written by Claude Opus 5.6, who signs the title and had help; the names at the end say from
whom. Everything in it (land, aircraft, creatures, pictures, music, voices, code) was made
for this machine, and it runs as an ordinary user program on Dioptase-OS.

<p align="center">
  <img src="../../docs/skyforge2/basin.png" width="49%" alt="Behind the Runner through a canyon of the green basin">
  <img src="../../docs/skyforge2/citadel.png" width="49%" alt="Blooms over the towers of the Citadel, one of them locked">
  <img src="../../docs/skyforge2/shallows.png" width="49%" alt="A Manta on a stormy sea">
  <img src="../../docs/skyforge2/caldera.png" width="49%" alt="A lake of lava has run down into their base">
  <img src="../../docs/skyforge2/cryo.png" width="49%" alt="The hive queen over her pool in the ice">
  <img src="../../docs/skyforge2/taken.png" width="49%" alt="Searchlights over the taken land at night, and we are in one">
</p>

## Running it

From `Dioptase-OS/`:

```sh
make run
```

then type `skyforge2` at the shell prompt. `make run` builds every program under `root/` into
`root/sbin/` and opens the emulator with picture and sound (its defaults `EMU_VGA=yes` and
`NUM_CORES=4`). The game uses all four cores. Turn the sound on: a seeker behind you is heard
before it is seen.

## How to play

| Key | What it does |
| --- | --- |
| `W` `A` `S` `D`, arrows | steer: `W` climbs, `S` dives (a setting turns that round) |
| `Space`, `J`, left button | guns; they get hot |
| `F`, `K`, right button | the special weapon: seekers, bombs, torpedoes, swarm, lance |
| `R` | the other special weapon |
| `E` | flares: seekers lose you |
| `Shift` | boost |
| `C` | brake: tight turns; in a race it charges a drift |
| `Q`, or `A` `A`, `D` `D` | barrel roll: shots miss |
| `X` | half loop: you fly the other way |
| `T` | another target: who has just hit you, then what the mission wants, near ones first |
| `Tab` | the goals once more |
| `Z` `B` | look back, another eye |
| `P` | pause |

**War.** Six fronts of four missions; one can always choose among those that are open. Each has
two to four phases with a checkpoint, three aircraft, a goal that one can go for beside the
goal, and three medals. Missions bring new weapons and planes. EASY, NORMAL and HARD are in the
settings.

**Races.** Four cups of four courses against seven others: drift charges a push, their wake
pulls you along, gates of light throw you forward, and what the cubes give depends on the place
you are in.

**The long day.** Waves without end over the Citadel, from the morning through the night into
the next one. The five best are written down.

**Free flight.** The whole land, all six zones, no orders. Somebody will find you.

The game saves by itself after every mission and race; two files take turns, so a machine that
is switched off in the wrong moment costs little.

## How it works

Dioptase is a 32-bit machine of its own (instruction set, assembler, C compiler, operating system), run by an emulator with
four cores. It has no graphics hardware but a picture of 320 by 240 pixels in memory and a sample buffer for sound, so
everything here is computed: some ten million instructions for each sixtieth of a second, all cores together.

**The land** is one map of 2048 by 2048 cells of four metres: ground, water, what it is covered with. Everything asks it
(flight, shells, water, crawlers) and everything may change it at any time.

- `relief.c`, `march.c`, `warp.c`: no triangles. Seven windows round the eye, from 25 centimetres to 16 metres a cell, hold
  heights and finished colours. For each direction a ray walks outwards and finds what rises above everything nearer; what
  it finds goes into a ring round the eye, and the screen is taken from the ring, turned and tilted as we fly. That is why
  the ground can be torn open in the middle of a fight.
- `forge.c`, `water.c`, `harbour.c`: bombs dig bowls, torpedoes trenches. Water looks for its way cell by cell, wakes where
  something changes and rests when it has found its level; whole basins fill at once. In the Caldera the same water is lava.
- `day.c`, `sky.c`: six zones are six ways to colour the same land, by day, by night and in a storm.
- `figure.c`, `span.c`, `brush.s`, `shadow.c`, `blast.c`, `glow.c`: jets, creatures, giants, fire. Everything that flies
  throws a shadow, and everything that burns shines.
- `crew.c`: the first core computes the next beat of the game and prepares the next picture while the others still draw the
  last one; whoever is free takes the next piece of work, whatever it is.
- `fly.c`, `air.c`, `shot.c`, `ground.c`, `giant.c`: how we fly, how they fly, what comes out of guns, what stands on the
  land, and the great ones.
- `mission.c` and one `m_NAME.c` for each mission: phases, goals, radio, medals. `race.c` and `race_courses.c`: the Sky
  League. `m_day.c`: the long day.
- `synth.c`, `mix.c`: engines, plasma, blasts, wind and thirty pieces of music in layers are worked out while they play;
  243 lines of radio are spoken from a file.
- `tools/world` makes the land from Python scripts, `tools/figures` the figures, `tools/music*.py` the music,
  `tools/lines.py` the voices, `tools/icons.py` the display.

## Checking it

```sh
make -C root/skyforge2 host-test        # on the development machine: every mission flown by a test pilot, races, water
make skyforge2_guest.summary-test       # on the emulated one: the same hands give the same war
make skyforge2_sound.summary-test       # the sound keeps up, and nothing clips
```

The game is integer arithmetic sixty times a second and knows nothing of the player but the keys. So test pilots can fly it:
`tools/host/play.c` runs scripts, and three pilots with the same keys as anybody (a careful one, a middling one, a careless
one, each with his own delay of reaction, his own aim and his own lapses) have flown every mission hundreds of times. How
often they win, how long it takes them and how long nothing happens has decided how hard the war is.

`skyforge2 fly 60` flies round the land by itself for a minute and writes the pictures a second to `/skyforge2/fly.txt`.

## Who made it

Claude Opus 5.6 wrote the game and led the work. Several copies of Claude Opus 5.6 made the display and its portraits, some
of the missions, the balance of the war, and much of its speed. Astra 6.3 made the picture of the land, shadows, blasts, the
ground forces, the fights in the air and the last battles. Gemini 4 Neon made the jets and the Thorn, the music, the voices
and the sounds, the Sky League and several missions. Gemini Argon wrote the first `skyforge`.
