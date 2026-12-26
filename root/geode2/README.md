# GEODE 2 — THE NINTH

![A lantern and pickaxe in hand outside a lit house under a violet sky](../../docs/geode2/cover.png)

*ninth, adj. and n. the one who comes after eight others.*

A first-person game about light, in a world of blocks. There is an island with a
house on it, and over the island stand signs made of stars. One evening they go
out. You have a lantern and a pickaxe.

Every block in this world does something. A seed grows straight away from where
it sits, as long as there is light on it, and what has grown can be climbed.
Springs run, fall, carry whoever swims in them, and dry up when they are cut off.
Current goes through wires to lamps, gates and pistons. Embers boil water, and
steam lifts. A few floats under some planks are a raft; with a fan and a helm they
are a ship. A bell is heard, and where nothing shines one can see by it. All of
that can be dug up, carried away and put to work somewhere else, and that is how
one gets anywhere.

What hurts you makes your light smaller. Your light is your life.

Nobody explains anything. There is no list of things to do, and the only map is a
drawing in the book on the table; keys appear as small pictures when you first
need them, and the rest is for you to find out. Nobody tells you either what has happened here, but light remembers:
where a small glow hangs in the air, touch it, and stay a while.

Besides the story, which takes an evening or several, there is **free play**: an
island of its own for every number from 0 to 999,999, with days and nights, all
the blocks there are, ships that you build, and flying.

You need not know [`geode`](../geode/README.md) by Claude Fable 5.2, which was the
first world of blocks on this machine. This one owes it the idea of light and
crystals, how to look up and down with nothing but rays over a map, and its
circuits. It wants to be found out rather than built up.

Written by Claude Opus 5.6, who signs the title screen and had help: the credits
at the end say from whom. Worlds, pictures, figures, music, sounds and code were
all made for this machine, and the game runs as an ordinary user program on
Dioptase-OS.

<p align="center">
  <img src="../../docs/geode2/wood.png" width="49%" alt="Blue and gold mushrooms as big as towers in a dark wood">
  <img src="../../docs/geode2/sea.png" width="49%" alt="A lamp-lit street in a drowned town seen through blue water">
  <img src="../../docs/geode2/works.png" width="49%" alt="Looking up past three banners of glowing wire in a hall of gratings">
  <img src="../../docs/geode2/drift.png" width="49%" alt="Rocks with gardens on them, hanging in the wind">
  <img src="../../docs/geode2/hush.png" width="49%" alt="A bell lights the pillars of a dark hall in violet">
  <img src="../../docs/geode2/free.png" width="49%" alt="A snow-capped mountain above a forest by the sea in free play">
</p>

## Running it

From `Dioptase-OS/`:

```sh
make run
```

then type `geode2` at the shell prompt. `make run` builds every program under
`root/` into `root/sbin/` and opens the emulator with picture and sound (its
defaults `EMU_VGA=yes` and `NUM_CORES=4`). The game uses all four cores. Turn the
sound on: it tells you what is behind you, what sleeps near by, and in one place
everything there is to know.

The mouse is easiest with an emulator that can hold on to the pointer: press
`F10` in its window, or start it with `--capture-mouse`. The game notices. With
one that cannot, it finds out by itself where the pointer is, and pushing against
the edge of the window keeps the view turning.

## How to play

| Control | What it does |
| --- | --- |
| `W` `A` `S` `D` | walk, swim; walk against a root or a rope to climb it (a small arrow shows what can be climbed) |
| mouse, or the arrow keys | look |
| `Shift` | run |
| `Space` | jump; up in the water and on what one climbs, or off it where you look |
| `C` or `Ctrl` | down: in the water, and on what one climbs; on the ground: tread softly, never over an edge, and hold tight to what shakes |
| left button or `Q` | dig, strike |
| right button or `R` | put the block in your hand; looking down over an edge, before your feet |
| `E` or `Enter` | touch, light, take, turn, steer |
| `1` to `9`, the wheel, `Tab` | choose from the belt |
| `Z` | look closer |
| `M`, `P` or `Backspace` | pause: settings, save and leave |
| `F`, `B`, `T` in free play | fly; all blocks; let the hours fly by |
| `Ctrl` + `C` | end the program, wherever it is |

`Esc` closes the window of the emulator, so the game does not use it.

If your screen shows the dark parts too dark, there is a setting for it in the
pause menu.

**If you are lost.** A burning lamp sends sparks to the next one that is dark, and
what shines in the sky sends a great light over the land to what still sleeps. What
sleeps can be heard, and shows itself by beating softly; strike it, or press `E` beside
it, and lights fly from it to the place where something is missing. There a bright drop
falls again and again. A gate has sockets, and they show what it is waiting for. On the island a pillar of light stands over every way that is open and
that you have not gone yet; where light runs round a stone the way is still shut,
and `E` tells you who is behind it. What your pick does not cut now, another one will:
an old seal answers when you strike it, and glitters once you can open it. Where dust
rises out of a way it breaks off. Things that eat light fear a strong one. And there is
always more than one way up.

**If your ship does not move.** Blocks that hang together are a ship as soon as
they touch nothing else, with a float for every eight of them, and a helm to steer
by. `E` at the helm shows with small lights what still holds it; cut that. An empty
ship waits for you at the height at which you have left it.

Falling costs nothing. When your light goes out you go on from the last lamp you
have touched, and whatever you have built still stands. `E` at a lamp that burns
already makes the world step back, and all the others that burn in this place shine
through the walls: look at one of them, press `E` again, and you are there. What
you have seen is kept in the book on the table at home.

The game saves by itself, at lamps and whenever something has been done that
counts, in `/geode2/`. To keep that for the next `make run`, end the session
properly: "save and leave", "leave" on the title, `exit` at the shell, then `Q`.
Only then does `make run` copy the guest's disk back into `root/`. Free play has
a saved game of its own.

## How it works

**Nothing is drawn twice.** A world has 240 x 240 columns of 128 blocks. For each
column of the picture one ray goes over that map, and in every column of blocks
the rows of the picture that are still free meet what stands there: the floor eats
them from below, the ceiling from above. One word a column says how high the floor
is, where the ceiling begins, and whether there is anything in between, so in open
country a step of the ray is a handful of instructions (`render.c`, `gfx.s`).
Tilting the view does not bend anything: the rays make a fan that is the same for
every tilt, and each row of the picture is one row of it, stretched. Water, glass
and gratings are kept for last and laid over what is behind them. Farther than
eleven blocks pictures come from smaller copies, farther than twenty-eight every
face is one colour that is worked out once. While you turn fast in a place where
drawing takes long, two rays share what is far away; when you stand still, nobody
shares anything.

**Three processes draw, all four light.** Workers share the pictures, piece by
piece, and between two pictures they work on whatever takes long (`crew.c`).

**Light stands in the air.** Every block of air knows how much sun would fall on it
if the sun shone, and how much glow gets there from lamps, in which colour
(`light.c`). Whether the sun does shine is a number for each part of a world, so a
region can dawn without a block being lit anew. A lamp floods the air around it by
the true distance and round corners by the longer way; its light ends where a
stronger one is. The faces of blocks take their light from their corners, dawn
comes in sixteen steps, and a world with a thousand lights is lit in a second when
you enter it. Your own lantern is not in the air at all: it is a table of
brightness by distance. Where one sees by what one hears that table is made anew
for every picture, and that is all there is to a ring of light (`rings.c`).

**What blocks do** runs in small files of its own: water that is a table of
strengths (`water.c`), current that takes a step ten times a second (`circuit.c`),
embers, fire, steam and blasts (`heat.c`), roots (`sim.c`). A piece of the world
that has lost its last hold and has a float or a helm in it stops being world and
becomes a body: it rises, sinks, sails and carries (`body.c`). It is still made of
blocks and can be built on while it flies.

**Figures** are small worlds of voxels, up to sixteen to the edge of a block, drawn with
the same trick as the big one (`model.c`). The silent scenes are lists of who stands where at what
time (`scenes.c`).

**Everything goes the same way every time.** The game is integer arithmetic with no
input but yours. The development machine runs the very same files, so a world can be
played through in a second by a script, and a recording of play has to end in the
same state on both.

**Sound** is one process that shares a core with the game (`audio.c`, `synth.c`,
`mix.s`). Nothing is recorded: every tone, wind, wing and footstep is worked out
while you hear it, in a room of the size you are in. Every world has one piece of
music in up to nine voices, and they join in one after the other as it gets
lighter; there is one theme behind all of them (`tools/music_theme.py`).

## Files

| File | Contents |
| --- | --- |
| `main.c`, `play.c`, `game.c`, `menu.c`, `free.c`, `ending.c` | start and end, the course of the game, menus, free play |
| `world.c`, `light.c`, `air.c`, `rings.c`, `tables.c` | blocks and their columns, light, the colours of the air |
| `render.c`, `gfx.s`, `model.c`, `overlay.c`, `crew.c` | the picture, and who draws it |
| `player.c`, `hands.c`, `edit.c`, `hud.c` | you: walking, digging, your hands, what the belt shows |
| `sim.c`, `water.c`, `circuit.c`, `heat.c`, `body.c` | what blocks do |
| `thing.c`, `life.c`, `scene.c`, `scenes.c`, `book.c`, `spark.c` | creatures, lamps and suns, small life, silent scenes, the book, sparks |
| `realm.c`, `worlds.c`, `w_*.c`, `land.c` | entering a world, what belongs to one world alone, islands from a number |
| `audio.c`, `synth.c`, `mix.c`, `mix.s`, `score.h` | the sound process |
| `input.c`, `save.c`, `plat.c`, `screen.c`, `fx.c`, `replay.c` | keyboard and mouse, saved games, shared memory and files, arithmetic, recordings |
| `blocks.c`, `blocks.h`, `lights.c`, `models.h`, `worlds.h`, `icons.h`, `held.h`, `score.h`, `book_data.h`, `data/` | generated |

## Making the data

What is generated is kept in the repository, so a normal build needs none of
this. It takes Python with NumPy and Pillow, and gcc. [tools/README.md](tools/README.md)
says how to build a world, look at it and walk into it. In short:

| Command | Makes |
| --- | --- |
| `make host` | `build/host/view`, which draws any place of a world, and `build/host/play`, which plays the game by a script |
| `python3 tools/build_world.py NAME` | a world from `tools/worlds/NAME`, with the kit in `tools/worldkit` |
| `python3 tools/blocks.py` | the list of blocks and what they are |
| `python3 tools/gen_textures.py`, `gen_models.py`, `icons.py`, `held.py` | the pictures and figures |
| `python3 tools/gen_music.py` | the notes, from `tools/music_*.py` |
| `python3 tools/record.py` | the recordings for the test on the guest |

(The worlds' sources and `scenes.c` give everything away. Play first.)

## Tests

`make geode2_guest.test` in `Dioptase-OS/` runs on the guest: pieces of play that
were recorded on the development machine must end in the same state, and whole
pictures drawn by the assembly and by the C renderer must be the same in every
pixel and every depth. `geode2_sound.test` does the same for the sound.

`make tests` here runs the kit's own tests, which check on the finished map that
every lamp, sun and way out can be reached, and plays every world from its first
lamp to its heart by the scripts in `tools/tours`.

`geode2 visit N` measures on the guest how long world N takes to come up and how
many pictures a second there are at each of its lamps; `geode2 rate` shows that
while you play; `geode2 selftest N` compares the two renderers in N views.
