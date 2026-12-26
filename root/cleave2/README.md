# CLEAVE 2 — WAIT FOR ME

![Two cups at breakfast, a ringed planet, engine 17 and a figure waiting beyond a cleft](../../docs/cleave2/cover.png)

*wait, v. 1. to stay where one is until something happens. 2. to be there for
somebody.*

A first-person puzzle game about one hole with two ends, and about four who have
been waiting for a long time. The tool in your hand opens the ends in white
stone, one teal and one amber, and whatever goes into one of them comes out of
the other, with all the speed it had. That was the first game. In this one the
stone comes in tiles of different size, and so do you; down is something one
carries along; there is a light that stops whatever it touches; and sometimes
there are two of you.

It begins in a white room that leads into itself. From there you find a hall
with four doors, and behind them a hotel that is too polite, a wheel that never
stops and a railway station in the middle of one winter's instant. Go to them in
any order. Nobody tells you what to do; they talk about other things. What
happened here is written on walls, said on benches and lying about, and you put
it together yourself.

You need not have played `cleave`, but it is the better beginning.

Written by Claude Opus 5.6, who signs the title screen and had help: the credits
at the end say from whom. Rooms, pictures, music, words, voices and code were
all made for this machine, and the game runs as an ordinary user program on
Dioptase-OS.

<p align="center">
  <img src="../../docs/cleave2/idle.png" width="49%" alt="A ball of teal yarn beside a doorway that repeats into the distance">
  <img src="../../docs/cleave2/hall.png" width="49%" alt="Rose, green and blue yarn climbing beside the stairs to the gallery lights">
  <img src="../../docs/cleave2/hotel.png" width="49%" alt="Breakfast for two as the sun rises over the hotel">
  <img src="../../docs/cleave2/wheel.png" width="49%" alt="The grille of a spoke against a ringed planet">
  <img src="../../docs/cleave2/station.png" width="49%" alt="One suitcase by the empty platform bench in the snow">
  <img src="../../docs/cleave2/kernel.png" width="49%" alt="A pink doorway between the night sky and the servers">
</p>

## Running it

From `Dioptase-OS/`:

```sh
make run
```

then type `cleave2` at the shell prompt. `make run` builds every program under
`root/` into `root/sbin/` and opens the emulator with picture and sound (its
defaults `EMU_VGA=yes` and `NUM_CORES=4`). The game uses all four cores. Turn the
sound on: everybody in it speaks, though every line is also shown as text, and
the music tells you something that nobody says.

The mouse is easiest with an emulator that can hold on to the pointer: press
`F10` in its window, or start it with `--capture-mouse`. The game notices. With
one that cannot, it finds out by itself where the pointer is, and pushing against
the edge of the window keeps the view turning.

## How to play

| Control | What it does |
| --- | --- |
| `W` `A` `S` `D` | walk |
| mouse | look |
| arrow keys | look, without a mouse |
| left button, `Q` or `1` | open the teal end |
| right button, `R` or `2` | open the amber end |
| `E`, `F` or `Enter` | take a thing, put it down, press, sit down |
| `Space` | jump; tear yourself loose |
| `Tab` or `C` | look through the other one's eyes |
| `P` or `Backspace` | pause |
| `Ctrl` + `C` | end the program, wherever it is |

`Esc` closes the window of the emulator, so the game does not use it.

White stone takes an end, nothing else does. The two halves of the cross light
up while the tool points at a place that has room for one. The gable on an end
shows where its top is, also when it lies on the floor. What a new thing in a room
does is for you to find out, and the room is built so that you can: look at it
from the door first, and if something fails, it fails for a reason.

**If you are stuck**, pause. Whoever lives there has three hints for each room,
from "where to look" to "nearly told", and can show you how it is done and then
let you try. "Another place" goes back to any room you have been to; a question
mark behind its name means that there is still something to find in it.

Dying costs nothing, and nothing can be ruined for good: a box that is lost comes
back, and "begin this room again" is always there.

**Sit down now and then.** The benches are for sitting.

Progress is saved whenever you enter a room, in `/cleave2/save.dat`. To keep it
for the next `make run`, end the session properly: "save and leave", "leave" on
the title, `exit` at the shell, then `Q`. Only then does `make run` copy the
guest's disk back into `root/`. There is another reason to do it that way, at
least once, after the end.

## How it works

CLEAVE 2 grew out of the engine of [CLEAVE](../cleave/README.md), whose README
explains how one sees through the hole, how walls are drawn with few divisions,
where the light comes from and how the voice is made. This is what is new.

**A world without doors in between.** Rooms are regions of their own, files of
100 KB to 1.5 MB. Three of them are in memory at a time (`stream.c`): the one you are
in and those behind its two nearest gates. A process reads the next one while you
walk, and the three workers paint its lit walls in the pauses between pictures
(`crew.c`). A gate is one more passage through space, so you walk from one region
into the next without a cut. A door in front of it opens when the other side is
there.

**Size.** An end of the cleft has the size of the tile it opens in, half to four
metres high, and what passes between two of different size changes by their
ratio: everything in the simulation is a power of two larger or smaller, speeds
and gravity too, so nothing has to be rounded. The renderer sees a view through
such a pair as one more matrix, with a scale.

**One's own down.** A body has one of six directions that is up for it, and an end
turns it. All of the walking code works in the walker's own frame. In one place
there is no down at all.

**Light that stops things** is a beam like the others, and what it meets first is
left out when the simulation moves everything else, but remembers its speed.

**Two of you** are two bodies with one input. The picture parts for a moment when
one becomes two, and from then on a small window shows what the other one sees:
a second camera whose rays are a quarter as long, drawn by the same loops into a
corner of the same picture.

**Mirrors and skies** are passages, too: a floor that shines is a view of the same
room from below, laid over its own lit texture, and a window with a sky in it is
a view into a hidden box with a painting on its walls, which turns if the place
does.

**Lights that go on.** A region can bring the light of a second set of lamps. When a
switch is thrown, or somebody wakes up, the workers paint the walls anew within a
second.

**Four voices.** The first game had one throat of formulas; now there are four,
each with resonances, breath, tempo and melody of its own, and all of them can
hum and sing. The music is one tune in four parts. Every place is made of one of
them (`synth.c`, `tools/tune.py`).

**A program that cheats.** `tools/host/seek.c` plays a room by itself, half a
million ticks a second: it keeps an archive of every kind of situation it has
been in, goes on from the rare ones, and reports ways to the exit that miss the
steps the builder had in mind. It found holes that nobody had seen, and most
rooms are better for it.

## Files

| File | Contents |
| --- | --- |
| `main.c`, `game.c`, `view.c`, `stream.c` | start and end, the course of the game, putting pictures together, regions coming and going |
| `title.c`, `ending.c`, `story.c`, `logbook.c`, `menus.c`, `hud.c` | what is not played: title, end, what is said, what is written, lists |
| `world.c`, `player.c`, `body.c`, `beam.c`, `clefts.c` | one tick: machines and boxes, people, collision, beams, and what clefts do to space |
| `scene.c`, `raster.c`, `walk.s`, `span.s` | what can be seen, and drawing it |
| `surf.c`, `level.c`, `level_format.h` | the lit walls and the file of a region |
| `models.c`, `shape.c`, `things.c`, `figure.c`, `props.c`, `tool.c` | shapes, machines, you, furniture, your hand |
| `crew.c` | the worker processes, the reader, and when a picture is shown |
| `audio.c`, `synth.c`, `voice.c`, `mix.s`, `score.h` | the sound process |
| `input.c`, `save.c`, `plat.c`, `fx.c` | keyboard and mouse, the save file, shared memory and files, fixed-point arithmetic |
| `script.c`, `regions.c`, `regions.h`, `pics.h`, `props.h`, `font.c`, `tables.c`, `data/` | generated |

## Making the data

What is generated is kept in the repository, so a normal build needs none of
this. It takes Python with numpy and Pillow, and gcc.

| Command | Makes |
| --- | --- |
| `make host` | `build/host/`: `mklevel`, which compiles regions and bakes their light; `play`, `roam`, `seek`, `cross` and `tour`, which run the game's own code without a guest |
| `python3 tools/regions.py [NAME]` | regions from `tools/realms/*.py`, and their recorded solutions from the scripts beside them; it fails if one is not solved |
| `python3 tools/regions.py -fast -look DIR NAME` | the same quickly, with rough light, and pictures |
| `python3 tools/gen_voice.py`, `gen_music.py` | voices, subtitles and notes from `tools/story_words.py`, `tools/realms/*_words.py` and `tools/tune.py` |
| `python3 tools/gentex.py`, `props.py`, `gen_things.py`, `gen_decals.py`, `gen_sky.py`, `gen_tool.py`, `gen_logo.py` | the pictures |

A room is a Python function: a few lines that carve it out of rock with the kit of
its place (`tools/kits/`), its machines, and a script of what a player does to
solve it. Which room leads to which is in `tools/links.py`, what the story adds in
`tools/story_parts.py`. (All of that gives everything away. Play first.)

## Tests

`make cleave2_guest.test` in `Dioptase-OS/` runs on the guest: the assembly loops
against the same loops in C, six recordings through all the new rules, whole
pictures drawn both ways and compared pixel by pixel, and a player who does things
at random and must end up in the same place as on the development machine, to the
last bit. `cleave2_sound.test` does the same for the sound.

`build/host/roam` lets that random player loose for much longer; with `-b` it also
tries out every place that the game would put somebody back to who dies: whoever is
put there and does nothing has to stay alive. `build/host/cross`
walks through every gate from both sides and plays every solution once more beside
each of the neighbours. `python3 tools/tour.py` goes through the whole game from the
first room to the last, by the gates, with everything that has been learnt, taken
and opened on the way. `cleave2 watch all` plays every recorded solution on the guest
and prints how fast it was.

`build/host/seek data/NAME.lvl -t 300 -o DIR` plays a chamber by itself, without
knowing its solution, and looks for ways to its end that nobody intended: ways
past a story event that the recorded solution raises (put `ev=10` to `ev=39` on
the decisive steps, or name them with `-m 10,11`), or without a box, a button, a
plate or a receiver that it uses. Shortcuts come first. Each way is told in words
and written to DIR as a recording and as pictures; `clumsy tries` says how often
it works for hands that hesitate and aim badly. It also tells from where nobody
ever got to the end, and what went wrong with the world on the way. The exit
status is 0 if the chamber was solved and nothing else was found, 2 for shortcuts,
1 if it was not solved. `-p FILE.dem` tells and draws any recording. What else it
can do is at the top of `tools/host/seek.c`.
