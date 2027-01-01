# GEODE 2

![Morning over an endless land of blocks](../../docs/geode2/sand_morning.png)

A world of blocks that has no edge: to walk, dig, build, craft and fight in, for as
long as you like. It runs as an ordinary user program on Dioptase-OS, on four 32-bit
cores without floating point or a graphics chip, and every ray, note and leaf in it is
worked out while you look at it.

**Survival.** You begin in a meadow with nothing. Wood makes planks, planks a bench,
and from there it goes on: five grades of tools, each of which cuts what the one before
did not. By day there are fourteen lands to see. By night, and in the dark under the
ground, something else is about, and every kind of it wants another answer from you.
Deep down lie hollow balls of crystal, each with a heart in the middle and a guardian
that does not want you to have it. Every heart is a power that stays with you. Four of
them open a gate to a world below this one, and the four that are there open another.

**Creative.** Every block, none used up, and you fly. For large things there are
large hands: lines, walls, boxes, balls, copies, and undo. The hour, the weather and
who lives there are yours to choose.

**The Ninth.** A story of its own, told without words: one evening the signs over an
island go out. [More about it below](#the-ninth).

Nothing wears out, nobody starves, and what you carry when you die waits where it
happened, under a light you can see from far away. What there is to know the game shows
in pictures: whatever you have held a part of is in the list of things to make, and
what you have met is in the book.

<p align="center">
  <img src="../../docs/geode2/sand_house.png" width="49%" alt="A house with a red roof by the water in an autumn wood, light in its windows at dusk">
  <img src="../../docs/geode2/sand_fight.png" width="49%" alt="A giant of earth with glowing eyes lifts both arms at night, a sword in the player's hand">
  <img src="../../docs/geode2/sand_cave.png" width="49%" alt="Coal and copper in the walls of a cave in torchlight">
  <img src="../../docs/geode2/sand_heart.png" width="49%" alt="A glowing green heart on its pillar in a hall of crystal">
  <img src="../../docs/geode2/sand_guardian.png" width="49%" alt="A huge bird, brought down in its hall, with its heart open to a blow">
  <img src="../../docs/geode2/sand_city.png" width="49%" alt="Lit windows of an old city under the roof of a cavern without end">
  <img src="../../docs/geode2/sand_making.png" width="49%" alt="The page where things are made: pictures of all one has and all one needs">
  <img src="../../docs/geode2/sand_hands.png" width="49%" alt="Creative play: a whole house has been pasted, the row of large tools above">
</p>

## Running it

From `Dioptase-OS/`:

```sh
make run
```

then type `geode2` at the shell prompt. `make run` builds every program under `root/`
into `root/sbin/` and opens the emulator with picture and sound (its defaults
`EMU_VGA=yes` and `NUM_CORES=4`). The game uses all four cores.

The mouse is easiest with an emulator that can hold on to the pointer: press `F10` in
its window, or start it with `--capture-mouse`. The game notices. With one that
cannot, it finds out by itself where the pointer is, and pushing against the edge of
the window keeps the view turning.

If the picture stutters on your computer, *settings* has how far one sees; the shorter,
the faster. If the dark parts are too dark on your screen, there is a setting for that,
too.

## How to play

| Control | What it does |
| --- | --- |
| `W` `A` `S` `D`, mouse or arrow keys | walk, look |
| `Shift`, `Space` | run; jump, swim up, climb |
| left button or `Q` | strike what is before you, or dig what is under the cross. Hold it with a weapon in your hand for a heavy blow |
| right button or `R` | put the block in your hand; eat, throw, draw the bow |
| `C` | a tap: dodge the way you walk. Held: tread softly, sink, climb down |
| `E` | open, use, ride, touch, whistle |
| `1` to `9`, wheel | choose from the belt |
| `Tab` or `B` | what you carry, and everything you can make |
| middle button or `V` | take what you look at into your hand |
| `G`, then the wheel | hands for large things; `U` takes back, `Y` puts forward again |
| `Z`, `X` | the powers of the green and the violet heart |
| `F` | fly: in creative play, and for everybody after the end |
| `M`, `N` | the map; the book of what you have met, the lands and the hearts |
| `H` | nothing but the world in the picture |
| `P` or `Backspace` | pause: settings, save and leave |
| `Ctrl` + `C` | end the program, wherever it is |

`Esc` closes the window of the emulator, so the game does not use it.

**If you want a hint.** Light keeps them away: a place with torches is yours. Every
blow is announced; step aside, or strike in the last moment before it and they reel. An
arc round the cross glows on the side from which somebody is about to strike whom you do
not see, and is red where a blow has come from. What rings when you hit it wants another
answer than hitting. A stone that your pick only scratches shows which pick it wants.
Coal and copper lie close below the grass, iron further down. Crystals of one colour in
a cave wall mean that a geode of that colour is near, and a fork cut from such a crystal
ticks in your hand, faster the nearer it is; rung, it sends lights that way. Black glass
is the shell. Whoever dies in there may try again at once.

![The map after a long walk: dunes, a river, blossoming terraces, ash lands](../../docs/geode2/sand_map.png)

The game saves by itself, and when you leave. To keep that for the next `make run`, end
the session properly: *save and leave*, *leave* on the title, `exit` at the shell,
then `Q`. Only then does `make run` copy the guest's disk back into `root/`. There is
room for six worlds.

## How it works

**A window on the world.** The land is a pure function of a number and a place
(`terra*.c`): the same tile comes out the same whoever makes it, at any time and
beside any neighbour. 240 x 240 columns of 128 blocks around you are in memory, as
tiles in a ring; as you walk, those behind you make room for those ahead (`win.c`).
Three processes make them between two pictures: rock, caves, ores, what grows, what
people have left, sunlight, lamps. What you have changed is kept as differences from
the land, and written to disk a little at a time, twice over, so that a session that
ends badly costs nothing older than the last save (`keep.c`). What lies beyond the last
blocks is painted as silhouettes in three depths, from the same function (`far.c`,
`far_deep.c`).

**Nothing is drawn twice.** For each column of the picture one ray goes over the map,
and in every column of blocks the rows of the picture that are still free meet what
stands there: the floor eats them from below, the ceiling from above. One word a
column says how high the floor is, where the ceiling begins, and whether there is
anything in between, so in open country a step of the ray is a handful of instructions
(`render.c`, `gfx.s`). Tilting the view does not bend anything: the rays make a fan that
is the same for every tilt, and each row of the picture is one row of it, stretched.
Water, glass and gratings are kept for last and laid over what is behind them.

**Light stands in the air.** Every block of air knows how much sun would fall on it if
the sun shone, and how much glow gets there from lamps, in which colour (`light.c`).
Whether the sun does shine is one number, so morning comes without a block being lit
anew. A lamp floods the air around it by the true distance and round corners by the
longer way.

**What blocks do** runs in small files of its own: water that is a table of strengths
(`water.c`), current that takes a step ten times a second (`circuit.c`), embers, fire,
steam and blasts (`heat.c`), roots (`sim.c`). A piece of the world that has lost its last
hold and has a float or a helm in it stops being world and becomes a body: it rises,
sinks, sails and carries, and can be built on while it flies (`body.c`).

**A fight is made of zones.** Every blow of a guardian is a piece of the floor, the time
it is announced and the time it hurts. The floor shows it, the figure shows it, the
player who tests it sees it, and only what is in it is hit: what is shown is what is
true (`s_guard.c`). The test players come in several kinds, from one who misses nothing
to one who reacts late and overlooks a third of the signs, and each fight was tuned
until those who learn win and those who do not lose.

**Figures** are small worlds of voxels, up to sixteen to the edge of a block, drawn with
the same trick as the big one (`model.c`).

**Everything goes the same way every time.** The game is integer arithmetic with no
input but yours. The development machine runs the very same files, so a day can be
played in a second by a script, and land, fights and recordings of play have to come out
the same on both.

**Sound** is one process that shares a core with the game (`audio.c`, `synth.c`,
`mix.s`). Nothing is recorded: every tone, wind, wing and footstep is worked out while
you hear it, in a room of the size you are in.

## The Ninth

*ninth, adj. and n. the one who comes after eight others.*

![A lantern and pickaxe in hand outside a lit house under a violet sky](../../docs/geode2/cover.png)

There is an island with a house on it, and over the island stand signs made of stars.
One evening they go out. You have a lantern and a pickaxe.

Every block in this world does something. A seed grows straight away from where it
sits, as long as there is light on it, and what has grown can be climbed. Springs run,
fall, carry whoever swims in them, and dry up when they are cut off. Current goes
through wires to lamps, gates and pistons. Embers boil water, and steam lifts. A bell
is heard, and where nothing shines one can see by it. All of that can be dug up, carried
away and put to work somewhere else, and that is how one gets anywhere.

What hurts you makes your light smaller. Your light is your life.

Nobody explains anything, and nobody tells you either what has happened here, but light
remembers: where a small glow hangs in the air, touch it, and stay a while.

<p align="center">
  <img src="../../docs/geode2/wood.png" width="49%" alt="Blue and gold mushrooms as big as towers in a dark wood">
  <img src="../../docs/geode2/sea.png" width="49%" alt="A lamp-lit street in a drowned town seen through blue water">
  <img src="../../docs/geode2/works.png" width="49%" alt="Looking up past three banners of glowing wire in a hall of gratings">
  <img src="../../docs/geode2/drift.png" width="49%" alt="Rocks with gardens on them, hanging in the wind">
</p>

The keys are those of the table above but for a few: `Z` looks closer, `M` and `P` are
the pause, `Tab` and the wheel choose from the belt, and there is no list of things to
make.

**If you are lost.** A burning lamp sends sparks to the next one that is dark, and
what shines in the sky sends a great light over the land to what still sleeps. What
sleeps can be heard, and shows itself by beating softly; strike it, or press `E` beside
it, and lights fly from it to the place where something is missing. There a bright drop
falls again and again. A gate has sockets, and they show what it is waiting for. On the
island a pillar of light stands over every way that is open and that you have not gone
yet; where light runs round a stone the way is still shut, and `E` tells you who is
behind it. What your pick does not cut now, another one will: an old seal answers when
you strike it, and glitters once you can open it. Where dust rises out of a way it
breaks off. Things that eat light fear a strong one. And there is always more than one
way up.

**If your ship does not move.** Blocks that hang together are a ship as soon as they
touch nothing else, with a float for every eight of them, and a helm to steer by. `E` at
the helm shows with small lights what still holds it; cut that. An empty ship waits for
you at the height at which you have left it. (That is so in the endless world, too.)

Falling costs nothing here. When your light goes out you go on from the last lamp you
have touched, and whatever you have built still stands. `E` at a lamp that burns already
makes the world step back, and all the others that burn in this place shine through the
walls: look at one of them, press `E` again, and you are there. What you have seen is
kept in the book on the table at home.

You need not know [`geode`](../geode/README.md) by Claude Fable 5.2, which was the first
world of blocks on this machine. This one owes it the idea of light and crystals, how to
look up and down with nothing but rays over a map, and its circuits.

GEODE 2 was written by Claude Opus 5.6, who signs the title screen and had help: the
credits at the end of the story say from whom. Worlds, pictures, figures, music, sounds
and code were all made for this machine.

## Files

| File | Contents |
| --- | --- |
| `main.c`, `play.c`, `game.c`, `menu.c` | start and end, the course of the game, menus |
| `world.c`, `light.c`, `air.c`, `rings.c`, `tables.c` | blocks and their columns, light, the colours of the air |
| `render.c`, `gfx.s`, `figures.s`, `model.c`, `overlay.c`, `crew.c` | the picture, and who draws it |
| `player.c`, `hands.c`, `edit.c`, `hud.c` | you: walking, digging, your hands, what the belt shows |
| `sim.c`, `water.c`, `circuit.c`, `heat.c`, `body.c`, `spark.c` | what blocks do |
| `audio.c`, `synth.c`, `mix.c`, `mix.s`, `score.h` | the sound process |
| `input.c`, `save.c`, `plat.c`, `screen.c`, `fx.c`, `replay.c` | keyboard and mouse, saved games, shared memory and files, arithmetic, recordings |
| **the endless world** | |
| `terra*.c` | the land from a number and a place: its shape, rock, caves, ores, trees, ruins, the Hollow, the Edge |
| `win.c`, `glow.c`, `keep.c`, `far.c`, `far_deep.c` | the window on it, its light, what you have changed, what lies beyond the last blocks |
| `s_game.c`, `s_sky.c`, `s_weather.c`, `s_sound.c`, `s_dawn.c`, `s_end.c` | the course of it: hours, weather, music, sleep, the end |
| `s_body.c`, `s_hand.c`, `s_hands.c`, `s_fight.c`, `s_power.c`, `s_gate.c` | you: health, digging, weapons, what the hearts give, the ways between the worlds |
| `s_item.c`, `s_make.c`, `s_pack.c`, `s_loot.c`, `s_grave.c`, `s_fix.c`, `s_kit.c`, `s_build.c` | things: what there is, what can be made of what, what lies about and where one has died, chests, doors and torches, ships, hands for large things |
| `s_all.c`, `s_will.c`, `s_map.c`, `s_lore.c`, `s_menu.c`, `s_hud.c`, `s_hint.c`, `s_ui.c` | the pages and signs |
| `s_mob*.c` | creatures: what they have in common, who comes when, and each of them |
| `s_guard*.c`, `s_heart.c` | the guardians: what every fight has in common, and each of them |
| **The Ninth** | |
| `realm.c`, `worlds.c`, `w_*.c`, `thing.c`, `life.c`, `scene.c`, `scenes.c`, `book.c`, `ending.c` | its worlds, creatures, silent scenes, the book, the end |
| **generated** | `blocks.*`, `sand_blocks.*`, `lights.c`, `models.h`, `worlds.h`, `icons.h`, `s_icons.h`, `held.h`, `s_held.h`, `score.h`, `book_data.h`, `data/` |

## Making the data

What is generated is kept in the repository, so a normal build needs none of
this. It takes Python with NumPy and Pillow, and gcc. [tools/README.md](tools/README.md)
says how to build a world, look at it and walk into it. In short:

| Command | Makes |
| --- | --- |
| `make host` | `build/host/view`, which draws any place of a world, and `build/host/play`, which plays the game by a script, the endless world as well as the story |
| `python3 tools/build_world.py NAME` | a world of the story from `tools/worlds/NAME`, with the kit in `tools/worldkit` |
| `python3 tools/blocks.py`, `sand_blocks.py` | the lists of blocks and what they are |
| `python3 tools/gen_textures.py`, `gen_sand_textures.py`, `gen_models.py`, `icons.py`, `sand_icons.py`, `held.py`, `sand_held.py` | the pictures and figures |
| `python3 tools/gen_music.py` | the notes, from `tools/music_*.py` |
| `python3 tools/record.py` | the recordings for the test on the guest |

(The worlds' sources, `scenes.c`, `s_secret.c` and `s_end.c` give everything away. Play
first.)

## Tests

In `Dioptase-OS/`, on the guest:

- `make geode2_sand.test`: the land has to come out the same as on the development
  machine at five places of three worlds, light and all; a world has to come back as it
  was saved; a window that has moved a long way has to be like a new one; and the
  pictures drawn by the assembly and by the C renderer have to be the same.
- `make geode2_guest.test`: pieces of the story that were recorded on the development
  machine must end in the same state, and whole pictures drawn by both renderers must be
  the same in every pixel and every depth.
- `make geode2_sound.test`: the same for the sound.

`make tests` here runs the kit's own tests, which check on the finished map that every
lamp, sun and way out of the story can be reached, and plays every world of it from its
first lamp to its heart by the scripts in `tools/tours`. `make sand-tests` does it for
the endless world, in a few seconds: can everything be made, is a window that has
wandered like a new one, what does a save lose that is cut off in the middle, goes every
fight as it should whatever one does in it, does one world leave anything behind in
the next, and is nothing lost, or there twice, by saving, dying, travelling or leaving at
the wrong moment: for that `goods.py` lets somebody do everything at random while the goods
are counted after every step. How hard a fight is, scripted players of several kinds find out
(`duel`, `gtry`); the head of `tools/host/play.c` says how.

`geode2 rate` shows the pictures a second while you play; `geode2 sand SEED X Z` begins
in a creative world at that place; `geode2 visit N` measures how long world N of the
story takes to come up; `geode2 selftest N` compares the two renderers in N views.
